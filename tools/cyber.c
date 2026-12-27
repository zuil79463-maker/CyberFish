#define _WIN32_WINNT 0x0601
#define UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <time.h>
#include <stdlib.h>
#include <math.h>
#include "saves.h"
#include "bait_model.h"
#include "blind_box.h"
#include "render/renderer.h"
static Game g;
static bool swapping, from_gallery;
static int swipe_y, slide, box_scroll, box_origin;
static bool dragged;
static uint32_t sale_uid;
static struct {
    uint64_t pressed;
    int x,y;
    uint32_t uid;
    bool held;
} box_drag;
static uint32_t gallery_time;
static Food food;
static const WCHAR *species[] = {L"蓝吊鱼",   L"小丑鱼", L"黄吊鱼", L"水母", L"绿吊鱼",
                                 L"斑马异型", L"斗鱼",   L"飞角鱼", L"海龟", L"海马",
                                 L"金鱼",     L"狮子鱼", L"蝶鱼"};
static const WCHAR *traits[] = {L"活泼", L"温和", L"胆小", L"好奇", L"独立", L"贪吃", L"懒惰", L"亲人"};
static const WCHAR *diet[] = {L"普通", L"营养", L"健康"};
enum { TANK, GALLERY, SHOP, BOXPAGE, PAIR, PROFILE, MODEL, RENAME, BAIT, ARCADE, BOOK, FUSION };
static int page, selected, angle, down, dx, base;
enum { SHEET_H = 640, SHEET_MS = 300 };
static int sheet_height, sheet_start, sheet_left, sheet_duration, pressed_button;
static bool sheet_visible(void) {
    return sheet_left || (page == PROFILE && sheet_height < SHEET_H) ||
           (page == GALLERY && sheet_height > 0);
}
enum { ZOOM_MS = 400 };
static int zoom_ms, return_angle;
static bool transitioning;
static float zoom_fraction(void) {
    float u = (float)zoom_ms / ZOOM_MS;
    return u*u*(3.f - 2.f*u);
}

static struct {
    int slot[3], drag, candidate, x, y, start_x, start_y, scroll, start_scroll;
    uint64_t pressed;
    bool stored;
    int other_scroll;
} pairing;
static bool menu = true, testing;
static int64_t offset;
static uint64_t now, hide, until, last, save_at;
static WCHAR note[96], editing[17];
static DWORD image[HEIGHT][WIDTH], preview_mesh[HEIGHT][WIDTH];
static DWORD (*render_target)[WIDTH] = image;
static HDC screen;
static HFONT normal, title, small;
static const COLORREF white = RGB(234, 246, 255), muted = RGB(153, 184, 205),
                      mint = RGB(93, 235, 204), navy = RGB(14, 28, 43);
static struct {
    RECT r;
    int id;
} buttons[48];
static int count;
static DWORD tank_image[HEIGHT*2][WIDTH*2];
static void tank_band(int x,int y,int w,int h,const uint8_t *b) {
    for (int j=0;j<h;j++)
        for (int i=0;i<w;i++,b+=3)
            tank_image[y+j][x+i]=(b[0]<<16)|(b[1]<<8)|b[2];
}
static void band(int x, int y, int w, int h, const uint8_t *b) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++, b += 3)
            render_target[y + j][x + i] = (b[0] << 16) | (b[1] << 8) | b[2];
}
static void notice(const char *s) {
    MultiByteToWideChar(CP_UTF8, 0, s, -1, note, 96);
    until = now + 2600;
}
static void save(void) {
    if (!write_save(&g))
        notice("保存失败，请检查磁盘权限");
    save_at = now + 300000;
}
static int product, bait;
enum { BOX_SLOT=SPECIES, OPEN_BLIND_BOX=47, KEEP_PRIZE=48, SELL_PRIZE=49,
       LID_RISE=480, PRIZE_SHOW=650, PRIZE_READY=880, LID_CLOSE=320 };
static uint64_t box_started, box_closes;
static int prize_press;
static bool box_busy(void) { return g.box_prize.uid || (page==SHOP && product==BOX_SLOT && now<box_closes); }
static bool prize_ready(void) {
    return g.box_prize.uid && now-box_started>=PRIZE_READY;
}
static float lid_height(void) {
    float t=g.box_prize.uid ? min(1.f,(now-box_started)/(float)LID_RISE)
                           : now<box_closes ? (box_closes-now)/(float)LID_CLOSE : 0.f;
    return t*t*(3-2*t);
}
static uint32_t stage_genes(int index) {
    return page==SHOP || page==BAIT ? 0 : g.pet[index].genes;
}
static bool box_slot(int index) { return page==SHOP && index==BOX_SLOT; }
static bool stage_page(int p) { return p == GALLERY || p == SHOP || p == BAIT; }
static int stage_species(void) { return page == SHOP ? product : g.pet[selected].species; }
enum { PAGE_STEP = 600 };
static int slide_start, slide_left, slide_duration, drag_origin;
static int stage_count(void) {
    return page==BAIT ? 3 : page==SHOP ? SPECIES+1 : g.tank.count;
}
static int *stage_index(void) {
    return page==BAIT ? &bait : page==SHOP ? &product : &selected;
}
static void rect(int x, int y, int w, int h, COLORREF color, int r) {
    HGDIOBJ pen = SelectObject(screen, GetStockObject(NULL_PEN)),
            brush = SelectObject(screen, GetStockObject(DC_BRUSH));
    SetDCBrushColor(screen, color);
    RoundRect(screen, x, y, x + w + 1, y + h + 1, r, r);
    SelectObject(screen, brush);
    SelectObject(screen, pen);
}
static void label(int x, int y, int w, int h, HFONT font, COLORREF c, bool center, const WCHAR *fmt,
                  ...) {
    WCHAR s[180];
    va_list ap;
    va_start(ap, fmt);
    vswprintf(s, 180, fmt, ap);
    va_end(ap);
    RECT r = {x, y, x + w, y + h};
    SelectObject(screen, font);
    SetTextColor(screen, c);
    DrawTextW(screen, s, -1, &r,
              DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX |
                  (center ? DT_CENTER : DT_LEFT));
}
static void button(int x, int y, int width, int id, const WCHAR *s, bool active) {
    buttons[count].r = (RECT){x, y, x + width, y + 54};
    buttons[count++].id = id;
    rect(x, y, width, 54, active ? mint : RGB(26, 48, 68), 16);
    label(x, y, width, 54, normal, active ? navy : white, true, L"%ls", s);
}
static const WCHAR *name(Pet *p) { return p->name[0] ? (WCHAR *)p->name : species[p->species]; }
#include "effects.h"
static int adjacent(int direction) {
    int n=stage_count();
    return (*stage_index()+n+direction)%n;
}
static void settle_slide(void) {
    slide_start=slide;
    slide_left=slide_duration=slide ? 150+abs(slide)*180/PAGE_STEP : 0;
}
static void advance_slide(int ms) {
    if (!slide_left) return;
    slide_left=max(0,slide_left-ms);
    float t=(float)slide_left/slide_duration;
    // Ease away from the release velocity, reaching rest at the pedestal centre.
    slide=(int)lroundf(slide_start*t*t*(2.f-t));
    if (!slide && receipt.view==page && receipt.waiting) {
        receipt.waiting=false;
        receipt.start=now;
    }
}
static void flip(int direction) {
    if (stage_count()<2 || box_busy()) return;
    // Rebase both models without changing either screen position at release.
    receipt.view=0;
    *stage_index()=adjacent(direction);
    slide=max(-PAGE_STEP,min(PAGE_STEP,slide+direction*PAGE_STEP));
    settle_slide();
}
static void gallery_band(int x,int y,int w,int h,const uint8_t *rgb) {
    // The standalone viewer writes a caption after its 3D pass.
    if (x == 136 && w == 208 && y >= 282) return;
    band(x,y,w,h,rgb);
}
enum { HOLD_MS = 450, FADE_MS = 550, SWIM_MS = 8400, RETURN_MS = 1200 };
static struct {
    uint64_t pressed;
    int fade, elapsed;
    bool active, consumed;
    float amount, x, y, zoom;
    int start,route;
} demo;
static unsigned swim_sequence;
// Carry the extra tail beats through the return and subsequent gallery frames.
static uint32_t stage_offset;

static int shortest_turn(int delta) {
    return (delta % 360000 + 540000) % 360000 - 180000;
}

// A single press starts at most one routine, even if held past the return.
static void trigger_swim(uint64_t tick) {
    if (g.pet[selected].health==1 || !down || dragged || demo.consumed || tick - demo.pressed < HOLD_MS)
        return;
    demo.consumed = true;
    demo.start = angle;
    demo.route = swim_sequence++ % 2;
    demo.elapsed = 0;
    demo.active = true;
}

// Catmull-Rom interpolation preserves the tangent as a fish sweeps through
// the foreground, dives away, banks and glides back to its starting pose.
typedef struct { float x,y,z; } SwimPoint;
static SwimPoint swim_path(float t) {
    static const SwimPoint paths[][15]={{
        {260,88,0},{0,0,0},{-245,-60,-55},{-144,106,-150},
        {215,118,55},{248,-20,120},{-28,-79,185},{-263,12,2},
        {-97,166,-149},{135,142,-170},{265,30,-45},{170,-52,18},
        {0,0,0},{-250,56,0},{-260,60,-94}
    },{
        {245,-35,0},{0,0,0},{-200,130,-45},{-260,48,60},
        {-72,-75,158},{215,-58,12},{245,148,-115},{18,105,-180},
        {-222,-35,40},{-104,59,180},{182,122,72},{196,43,15},
        {0,0,0},{-235,-40,0},{-260,-60,54}
    }};
    const SwimPoint *path=paths[demo.route];
    int i=(int)t;
    float u=t-i;
    float w[]={-.5f*u*(1-u)*(1-u),1+u*u*(1.5f*u-2.5f),
               u*(.5f+u*(2-1.5f*u)),.5f*u*u*(u-1)};
    SwimPoint p={0};
    for (int j=0;j<4;j++) {
        p.x+=path[i+j].x*w[j];
        p.y+=path[i+j].y*w[j];
        p.z+=path[i+j].z*w[j];
    }
    return p;
}
// This isolated animation never moves the saved aquarium pet or changes its stats.
static void model_frame(int ms) {
    trigger_swim(now);
    if (demo.active) {
        demo.elapsed = min(SWIM_MS + RETURN_MS, demo.elapsed + ms);
        demo.active = demo.elapsed < SWIM_MS + RETURN_MS;
    }
    bool returning = demo.elapsed > SWIM_MS;
    demo.fade = returning ? SWIM_MS + RETURN_MS - demo.elapsed : min(FADE_MS, demo.elapsed);
    if (!demo.fade) {
        if (demo.amount > 0.f)
            angle = demo.start;
        else if (!down || demo.consumed)
            angle = (angle + ms * 15) % 360000;
        demo.amount = 0;
        render_variant(stage_species(), angle, (uint32_t)now + stage_offset, 256, g.pet[selected].genes, gallery_band);
        return;
    }
    float u = (float)demo.fade / (returning ? RETURN_MS : FADE_MS);
    float blend = u*u*(3.f-2.f*u);
    demo.amount = blend;

    // Keep the tangent velocity across the last lap, then coast to a stop.
    float path_ms = returning ? SWIM_MS + RETURN_MS * (1.f-u*u*u*u*u) / 5.f : demo.elapsed;
    float t=path_ms*(11.f/SWIM_MS);
    SwimPoint p=swim_path(t), before=swim_path(max(0.f,t-.04f)), after=swim_path(t+.04f);
    float vx=after.x-before.x, vy=after.y-before.y, vz=after.z-before.z;
    float speed=sqrtf(vx*vx+vz*vz);
    stage_offset += (uint32_t)lroundf(ms*blend*min(.85f,.32f+speed*.021f));
    int heading=(int)(atan2f(vz,-vx)*57295.78f);
    // Derive spine bend from local curvature, independent of frame rate.
    int ahead=(int)(atan2f(after.z-p.z,p.x-after.x)*57295.78f);
    int behind=(int)(atan2f(p.z-before.z,before.x-p.x)*57295.78f);
    int bank=shortest_turn(ahead-behind);
    int yaw_delta=shortest_turn(heading-demo.start);
    if (blend<1.f) {
        // Stay on one angular branch while easing across +/-180 degrees.
        int anchor=shortest_turn(-demo.start);
        yaw_delta=anchor+shortest_turn(yaw_delta-anchor);
    }
    // Blend against the starting orientation near the endpoints only.
    angle=demo.start+(int)(blend*yaw_delta);
    if (returning) angle-=(int)(15.f*demo.fade*(1.f-blend)*(1.f-blend));
    demo.x=p.x*blend;
    demo.y=p.y*blend;
    // Only the departure and return change scale. Use depth for heading alone.
    demo.zoom=1.f-.52f*blend;
    int turn=(int)(blend*min(136,max(-136,bank/90)));
    FishInstance pose = {.species = stage_species(), .yaw = angle,
        .animation = (uint32_t)now + stage_offset, .clock = (uint32_t)now,
        .effort = (int)lroundf(min(158.f,58.f+speed*4)*blend), .lead = turn, .trail = turn, .bend = turn,
        .pitch = (int)(-12500.f*atan2f(vy,speed+2)*blend)};
    swim_variant(&pose,g.pet[selected].genes, band);
}

enum { PREVIEW_MS = 500 };
static int stage_size(int kind,uint32_t dna) {
    static const int magnification[SPECIES] = {150,160,143,102,147,152,123,120,125,100,115,113,135};
    if (models[kind].motion==HALFMOON && gene(dna,TAIL)==1) return 114;
    return magnification[kind];
}
static struct {
    bool active, tank_menu;
    uint64_t start;
    float stage;
    int x, y, scale, yaw, stage_yaw;
} preview;

static void focus_pet(void) {
    const FishInstance *f = &g.tank.fish[selected];
    g.tank.camera = (Camera){
        .x = max(0,min(f->x-WIDTH*UNIT/2,(TANK_W-WIDTH)*UNIT)),
        .y = max(0,min(f->y-HEIGHT*UNIT/2,(TANK_H-HEIGHT)*UNIT))};
}

enum { PANEL_MS=340 };
static struct {
    HDC previous;
    int source;
    uint64_t start;
    bool active, entering;
} panel;
static bool subpage(int p) { return p==SHOP || p==BAIT || p==PAIR || p==ARCADE || p==BOOK || p==FUSION; }

static void show(int p) {
    sale_uid=0;
    box_drag.held=false;
    if (p==BOXPAGE) { box_scroll=0; until=0; }
    panel.active=panel.previous && panel.source==page && g.tank.count &&
        ((page==GALLERY && subpage(p)) || (subpage(page) && p==GALLERY));
    if (panel.active) {
        panel.entering=p!=GALLERY;
        panel.start=GetTickCount64();
        until=0;
    }
    receipt.view=0;
    preview.active = false;
    slide=slide_left=0;
    sheet_left = 0;
    sheet_height = p == PROFILE ? SHEET_H : 0;
    bool entering = p == MODEL && page == GALLERY;
    bool leaving = page == MODEL && p == GALLERY;
    if (leaving && !transitioning)
        return_angle = angle;
    if (!entering && !leaving)
        zoom_ms = p == MODEL ? ZOOM_MS : 0;
    transitioning = (entering && zoom_ms < ZOOM_MS) || (leaving && zoom_ms > 0);
    if (p == MODEL || page == MODEL)
        memset(&demo, 0, sizeof demo);
    if (p == GALLERY && !g.tank.count) p=TANK;
    if (p == TANK)
        from_gallery = false;
    if (p == GALLERY) {
        from_gallery = true;
        selected = min(selected,g.tank.count-1);
    }
    if (stage_page(p) && !leaving) {
        slide = 0;
        gallery_time = 0;
    }
    // Keep the current mesh behind the moving profile, including the first paint.
    bool same_stage = (page == GALLERY && p == PROFILE) || (page == PROFILE && p == GALLERY);
    if (!transitioning && !same_stage && (page == MODEL || p == MODEL || stage_page(page) || stage_page(p))) {
        memset(image, 0, sizeof image);
        reset_damage();
    }
    page = p;
    menu = true;
    hide = now + 5000;
    count = 0;
    down = 0;
    if (p == PAIR || p==FUSION) {
        pairing.slot[0]=pairing.slot[1]=pairing.slot[2]=pairing.drag=-1;
        pairing.stored=false;
        pairing.scroll=pairing.other_scroll=0;
        until=0;
    }
}
// The same offset drives direct dragging, completion and short-swipe recovery.
static void settle_sheet(int target) {
    int start = sheet_height, time_before = gallery_time;
    if (page != target) {
        show(target);
        gallery_time = time_before;
    }
    slide = 0;
    sheet_start = sheet_height = start;
    int distance = abs((target == PROFILE ? SHEET_H : 0) - start);
    sheet_left = sheet_duration = distance ? 100 + (SHEET_MS-100)*distance/SHEET_H : 0;
}
static void update_sheet(int ms) {
    if (!sheet_left) return;
    sheet_left = max(0, sheet_left-ms);
    float t = (float)sheet_left / sheet_duration;
    int end = page == PROFILE ? SHEET_H : 0;
    sheet_height = end + (int)lroundf((sheet_start-end)*t*t*(3.f-2.f*t));
}
// Keep rendering the live mesh as it travels between the two layouts.
static void update_zoom(int ms) {
    zoom_ms = page == MODEL ? min(ZOOM_MS, zoom_ms + ms) : max(0, zoom_ms - ms);
    float z = zoom_fraction();
    int yaw = sine_mdeg(gallery_time * 30) * 22000 / 16384;
    angle = yaw + (int)(z * shortest_turn(return_angle - yaw));
    render_variant(stage_species(), angle, (uint32_t)now + stage_offset, 256, g.pet[selected].genes, gallery_band);
    transitioning = zoom_ms != (page == MODEL ? ZOOM_MS : 0);
}
static void start_preview(int destination) {
    bool entering = destination == GALLERY;
    preview.tank_menu = entering && menu;
    show(destination);
    if (!entering) {
        focus_pet();
        menu = false;
    }
    preview.active = true;
    preview.start = now = GetTickCount64();
    const FishInstance *f = &g.tank.fish[selected];
    preview.yaw = f->yaw;
    preview.stage_yaw = preview.yaw + shortest_turn(sine_mdeg(gallery_time*30)*22000/16384-preview.yaw);
    if (entering) stage_offset = f->animation - (uint32_t)now;
}

// Render the aquarium without the subject. Only the separate live mesh travels.
static void draw_tank(const Aquarium *a,const int *jaw) {
    uint32_t variants[TANK_CAPACITY]={0};
    for (int i=0;i<a->count;i++)
        for (int k=0;k<g.tank.count;k++)
            if (g.pet[k].uid==a->fish[i].uid) variants[i]=g.pet[k].genes;
    tank_variants(a,jaw,variants,tank_band);
}
static void update_preview(int ms) {
    if (page == TANK) focus_pet();
    if (now-preview.start >= PREVIEW_MS) {
        preview.active = false;
        memset(image,0,sizeof image);
        reset_damage();
        return;
    }
    Aquarium background = g.tank;
    background.fish[selected] = background.fish[--background.count];
    memset(image,0,sizeof image);
    reset_damage();
    draw_tank(&background,NULL);
    const FishInstance *f = &g.tank.fish[selected];
    float t = (float)(now-preview.start)/PREVIEW_MS;
    float u = t*t*(3.f-2.f*t);
    if (page == TANK) u = 1.f-u;
    preview.stage = u;
    preview.x = (int)lroundf((1.f-u)*2*(f->x-g.tank.camera.x)/UNIT + u*480);
    preview.y = (int)lroundf((1.f-u)*2*(f->y-g.tank.camera.y)/UNIT + u*210);
    preview.scale = (int)lroundf((1.f-u)*200*f->scale/UNIT + u*stage_size(f->species,g.pet[selected].genes));
    gallery_time = (gallery_time+ms)%12000;
    int yaw = sine_mdeg(gallery_time*30)*22000/16384;
    preview.yaw += shortest_turn(f->yaw-preview.yaw);
    FishInstance pose = *f;
    preview.stage_yaw += shortest_turn(yaw-preview.stage_yaw);
    pose.yaw = preview.yaw + (int)lroundf(u*(preview.stage_yaw-preview.yaw));
    pose.animation = (uint32_t)now + stage_offset;
    pose.effort = (int)lroundf((1.f-u)*min(152,f->effort));
    pose.pitch = (int)lroundf((1.f-u)*f->pitch);
    pose.bend = (int)lroundf((1.f-u)*f->bend);
    pose.lead = (int)lroundf((1.f-u)*f->lead);
    pose.trail = (int)lroundf((1.f-u)*f->trail);
    memset(preview_mesh,0,sizeof preview_mesh);
    reset_damage();
    render_target = preview_mesh;
    swim_variant(&pose,g.pet[selected].genes,band);
    render_target = image;
}
#include "care.h"
static void pair_hold(uint64_t tick);
static void box_hold(uint64_t tick) {
    if (box_drag.uid && !dragged && tick-box_drag.pressed>=HOLD_MS)
        box_drag.held=true;
}
// Feeding, turns and fin motion share one clock. Paints and pointer messages
// can arrive in bursts. Never advance a fish twice for the same elapsed time.
enum { TANK_STEP_MS=16 };
static int tank_remainder;
static bool step_tank(int elapsed,MotionInput input) {
    bool dirty=false;
    tank_remainder+=elapsed;
    while (tank_remainder>=TANK_STEP_MS) {
        tank_remainder-=TANK_STEP_MS;
        if (swim(&g,&food,TANK_STEP_MS,input)) {
            record_upgrades();
            dirty=true;
        }
    }
    return dirty;
}
static void frame(HWND w) {
    now = GetTickCount64();
    int ms = (int)min(100ULL, now - last);
    last = now;
    if ((page==PAIR || page==FUSION) && down) pair_hold(now);
    if (page==BOXPAGE && down) box_hold(now);
    bool dirty = advance_world((int64_t)time(NULL) + offset);
    care_tick();
    dirty |= interact();
    int x = 0, y = 0;
    if (GetForegroundWindow() == w && page == TANK) {
        x = ((GetKeyState(VK_RIGHT) < 0) - (GetKeyState(VK_LEFT) < 0)) * 30000;
        y = ((GetKeyState(VK_DOWN) < 0) - (GetKeyState(VK_UP) < 0)) * 30000;
    }
    dirty |= step_tank(ms,(MotionInput){x,y,true});
    if (dirty || now >= save_at)
        save();
    // Keep simulation and saving alive without rasterizing a hidden tank or shop.
    if ((page==TANK || page==SHOP) && !panel.active && !preview.active && IsIconic(w)) return;
    if (preview.active) {
        update_preview(ms);
        if (preview.active) {
            InvalidateRect(w,NULL,FALSE);
            return;
        }
    }
    update_sheet(ms);
    if (transitioning) {
        update_zoom(ms);
    } else if (page == TANK) {
        if (now >= hide)
            menu = false;
        draw_tank(&g.tank,food.jaw);
    } else if (stage_page(page) || sheet_visible()) {
        gallery_time = (gallery_time + ms) % 12000;
        if (!down) advance_slide(ms);
        int yaw = sine_mdeg(gallery_time * 30) * 22000 / 16384;
        if (page != BAIT) {
            uint32_t tick=(uint32_t)now+stage_offset;
            if (slide && stage_count()>1) {
                int other=adjacent(slide<0 ? 1 : -1);
                int kind=page==SHOP ? other : g.pet[other].species;
                // The renderer tracks dirty tiles for one target at a time.
                memset(preview_mesh,0,sizeof preview_mesh);
                reset_damage();
                render_target=preview_mesh;
                if (!box_slot(other)) render_variant(kind,yaw,tick,256,page==SHOP?0:g.pet[other].genes,gallery_band);
                render_target=image;
                memset(image,0,sizeof image);
                reset_damage();
            }
            if (g.box_prize.uid && now-box_started>=PRIZE_SHOW)
                render_variant(g.box_prize.species,yaw,tick,256,g.box_prize.genes,gallery_band);
            else if (!box_slot(product)) render_variant(stage_species(),yaw,tick,256,stage_genes(*stage_index()),gallery_band);
        }
    } else if (page == MODEL) {
        model_frame(ms);
    }
    InvalidateRect(w, NULL, FALSE);
}
static void paint_mesh(DWORD pixels[][960], int H, DWORD mesh[][WIDTH], int center_x,
                       int center_y, int scale, int extent, bool shadow) {
    enum { W = 960 };
    for (int y = 0; y < H; y++) {
        int sy = HEIGHT/2 + (y-center_y)*100/scale;
        if ((unsigned)sy >= HEIGHT) continue;
        int cx = center_x;
        for (int x = max(0,cx-extent); x < min(W,cx+extent); x++) {
            int sx = WIDTH/2 + (x-cx)*100/scale;
            if ((unsigned)sx < WIDTH && mesh[sy][sx])
                pixels[y][x] = shadow ? 0x020610 : mesh[sy][sx];
        }
    }
}
// Attenuate both models at the sides while keeping the pedestal stationary.
static void stage_model(DWORD pixels[][960],DWORD backdrop[][960],int height,
                        int index,int shift,DWORD mesh[][WIDTH]) {
    float u=fabsf((float)shift)/PAGE_STEP;
    float fade=u*u*(3.f-2.f*u);
    // The models slow and recede near the sides, clear of the navigation controls.
    int cx=480+(int)lroundf(shift*(1.f-.42f*u));
    int extent=(int)lroundf(300.f-138.f*u);
    if (fade>=1.f) return;
    if (box_slot(index)) {
        extent=126;
        draw_blind_box(pixels,cx,gallery_time,1.f-.55f*fade,0);
    } else if (page==BAIT) {
        extent=112;
        draw_bait_model(pixels,cx,index,gallery_time);
    }
    else {
        int kind=page==SHOP ? index : g.pet[index].species;
        int base_size=stage_size(kind,stage_genes(index));
        int size=(int)lroundf(base_size*(1.f-.55f*fade));
        paint_mesh(pixels,height,mesh,cx,142,size,extent,
                   page==SHOP && (!species_unlocked(&g,index) ||
                        (receipt.view==SHOP && receipt.waiting && receipt.unlock && receipt.item==index)));
    }
    unsigned alpha=(unsigned)lroundf(256.f*fade);
    if (!alpha) return;
    int left_edge=max(0,cx-extent), right_edge=min(960,cx+extent);
    for (int y=0;y<height;y++)
        for (int x=left_edge;x<right_edge;x++) {
            DWORD src=pixels[y][x], bg=backdrop[y][x];
            if (src==bg) continue;
            DWORD rb=((src&0xff00ff)*(256-alpha)+(bg&0xff00ff)*alpha)>>8;
            DWORD green=((src&0xff00)*(256-alpha)+(bg&0xff00)*alpha)>>8;
            pixels[y][x]=(rb&0xff00ff)|(green&0xff00);
        }
}
static void pedestal(int shift) {
    enum { W = 960 };
    float z = zoom_fraction();
    const int H = 338 + (int)lroundf(302.f*z);
    const float zoom_factor = 1.f + .8f*z;
    static DWORD backdrop[640][W], pixels[640][W];
    static int cached_height;
    if (cached_height != H) {
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                float local_y = (y - H/2) / zoom_factor + 169.f;
                float dx = (x - 480) / (460.f + 160.f*z);
                float dy = (local_y - 185) / 215.f;
                float glow = max(0.f, 1.f - dx * dx - dy * dy);
                glow *= glow;
                float u = (x - 480) / (213.f * zoom_factor), v = (local_y - 279) / 29.f;
                float r = u*u + v*v;
                int c = 7 + (int)(6*glow), b = 27 + (int)(54*glow), a = 16 + (int)(48*glow);
                if (r < 1.6f) {
                    float halo = (1.6f-r)*.625f;
                    a += (int)(26*halo);
                    b += (int)(25*halo);
                }
                if (r <= 1.f) {
                    c = 12; a = 45 + (int)(42*r); b = 62 + (int)(42*r);
                }
                if (fabsf(r-1.f)<.036f) { c=79; a=209; b=199; }
                if (fabsf(r-.77f)<.025f) { c=28; a=122; b=139; }
                pixels[y][x] = backdrop[y][x] = (c<<16)|(a<<8)|b;
            }
        }
        cached_height = H;
    }
    float fade = page == MODEL ? demo.amount : 0.f;
    if (fade == 0.f)
        memcpy(pixels, backdrop, H * sizeof pixels[0]);
    else if (fade >= 1.f)
        memset(pixels, 0, H * sizeof pixels[0]);
    else {
        unsigned gain = (unsigned)((1.f - fade) * 256.f);
        for (int y=0; y<H; ++y)
            for (int x=0; x<W; ++x) {
                DWORD c = backdrop[y][x];
                pixels[y][x] = ((((c & 0xff00ff) * gain) >> 8) & 0xff00ff)
                             | ((((c & 0x00ff00) * gain) >> 8) & 0x00ff00);
            }
    }
    // Fixed magnification per species keeps the body steady during tail strokes.
    uint32_t dna=stage_genes(*stage_index());
    int scale = box_slot(product)?0:(int)(stage_size(stage_species(),dna) * zoom_factor);
    int center_y = 142 + (int)lroundf(129.f*z);
    if (fade > 0.f) {
        scale = (int)lroundf(scale * demo.zoom);
        center_y += (int)demo.y;
        shift += (int)demo.x;
    }
    int extent = z > 0.f ? W/2 : 310;
    bool shadow = page == SHOP && !box_slot(product) && !species_unlocked(&g, product);
    if (stage_page(page) && shift && !preview.active && !transitioning) {
        int dir=shift<0 ? 1 : -1;
        stage_model(pixels,backdrop,H,*stage_index(),shift,image);
        if (stage_count()>1)
            stage_model(pixels,backdrop,H,adjacent(dir),shift+dir*PAGE_STEP,preview_mesh);
    } else if (box_slot(product)) {
        // The settled prize card completely covers the case and its light beams.
        if (!prize_ready()) draw_blind_box(pixels,W/2+shift,gallery_time,1.f,lid_height());
    } else if (page == BAIT)
        draw_bait_model(pixels,W/2+shift,bait,gallery_time);
    else if (!preview.active)
        paint_mesh(pixels,H,image,W/2+shift,center_y,scale,extent,shadow);
    if (page==SHOP) reveal_fish(pixels,backdrop,H);
    BITMAPINFO bi = {.bmiHeader = {.biSize=sizeof(BITMAPINFOHEADER),.biWidth=W,
        .biHeight=-H,.biPlanes=1,.biBitCount=32}};
    SetDIBitsToDevice(screen,0,(int)lroundf(68.f*(1.f-z)),W,H,0,0,0,H,pixels,&bi,DIB_RGB_COLORS);
}
static void shop(void) {
    int owned[SPECIES]={0}, unlocked=0;
    for (int i=0;i<g.tank.count+g.stored;i++)
        owned[g.pet[i].species]++;
    for (int i=0;i<SPECIES;i++) unlocked+=species_unlocked(&g,i);
    int free_slots=TANK_CAPACITY-g.tank.count-!!g.hatch;
    bool known=!box_slot(product) && species_unlocked(&g,product);
    rect(0,0,960,640,RGB(7,16,27),0);
    pedestal(slide);
    label(40,16,260,52,title,white,false,L"水族商店");
    label(300,19,320,46,normal,mint,true,L"已解锁  %d / %d",unlocked,SPECIES);
    label(610,19,172,46,normal,RGB(255,205,104),true,L"%d 金币",g.coins);
    label(780,18,160,46,small,muted,true,L"下滑返回");
    button(42,191,58,13,L"〈",false);
    button(860,191,58,14,L"〉",false);

    rect(42,442,876,146,RGB(14,31,46),22);
    WCHAR text[60];
    if (box_slot(product)) {
        if (box_busy() && !prize_ready()) {
            count=0;
            float h=lid_height();
            for (int i=0;i<18;i++) {
                float a=i*2.4f+now*.001f;
                float radius=(90+4*i)*h;
                sparkle(480+(int)(radius*cosf(a)),169+(int)(radius*.64f*sinf(a)),
                        1+(int)(h*(3+i%4)),i%2?mint:RGB(255,222,108));
            }
        }
        label(68,462,480,48,title,RGB(255,213,108),false,L"神秘盲盒");
        label(68,518,520,38,small,muted,false,L"%d 个品种随机抽取    ·    至少 1 项非标准特征",SPECIES);
        if (box_busy()) {
            label(606,488,286,54,normal,mint,true,g.box_prize.uid?L"正在开盒…":L"正在合盖…");
            return;
        }
        swprintf(text,60,L"开盲盒   ·   %d 金币",BLIND_BOX_PRICE);
        button(606,488,286,OPEN_BLIND_BOX,text,free_slots>0 && g.coins>=BLIND_BOX_PRICE);
        return;
    }
    label(68,462,440,48,title,white,false,L"%ls",species[product]);
    if (known)
        label(68,518,485,38,small,muted,false,L"已拥有 %d 只    ·    鱼缸空位 %d",owned[product],free_slots);
    else
        label(68,518,485,38,small,muted,false,L"购买后解锁原色    ·    鱼缸空位 %d",free_slots);
    swprintf(text,60,known?L"再买一只 · %d 金币":L"购买幼体 · %d 金币",PRICE);
    button(606,488,286,16,text,free_slots>0 && g.coins>=PRICE);
}

enum { PORTIONS_PER_BOX = 10 };
static const int bait_boxes[] = {1,10};
static void bait_options(void) {
    const WCHAR *effect[] = {L"饱食 +15    经验 +5", L"饱食 +20    经验 +10",
                             L"饱食 +15    健康 +15    经验 +5"};
    rect(0,0,960,640,RGB(7,16,27),0);
    pedestal(slide);
    label(36,14,300,52,title,white,false,L"鱼饵");
    label(320,17,320,46,normal,mint,true,L"%02d   /   03",bait+1);
    label(622,17,170,46,normal,RGB(255,205,104),true,L"%d 金币",g.coins);
    label(780,18,160,46,small,muted,true,L"下滑返回");
    button(42,191,58,13,L"〈",false);
    button(860,191,58,14,L"〉",false);
    if (!purchase_visible()) label(240,380,480,29,small,muted,true,L"左右滑动切换鱼饵");
    label(42,424,240,50,title,bait_color[bait],false,L"%ls鱼饵",diet[bait]);
    label(42,482,525,36,small,muted,false,L"%ls",effect[bait]);
    label(42,543,350,54,normal,white,false,L"库存   %d 份",g.stock[bait]);
    bool equipped=g.meal==bait && g.stock[bait]>0;
    if (g.stock[bait])
        button(236,543,200,23,equipped?L"使用中":L"切换使用",equipped);
    else
        label(236,543,340,54,small,muted,false,L"购买后自动切换");
    WCHAR text[48];
    for (int i=0; i<2; ++i) {
        int boxes=bait_boxes[i];
        swprintf(text,48,L"买 %d 盒   ·   %d 金币",boxes,boxes*bait_price[bait]);
        button(620,462+i*81,298,20+i,text,!i);
    }
}
static void gallery_info(void) {
    Pet *p = g.pet + selected;
    Experience xp = experience(p);
    label(36,14,300,52,title,white,false,L"我的宠物");
    button(816, 20, 124, 4, L"商店", false);
    button(816, 84, 124, 5, L"繁殖", false);
    button(816, 148, 124, 43, L"合成", false);
    button(816, 212, 124, 17, L"鱼饵", false);
    button(816, 276, 124, 31, L"小游戏", false);
    button(816, 340, 124, 40, L"图鉴", false);
    if (pending_medals(&g.journal)) rect(922,346,10,10,RGB(255,205,104),10);
    label(320,17,320,46,normal,mint,true,L"%02d   /   %02d", selected+1,g.tank.count);
    label(42,409,415,48,title,white,false,L"%ls",name(p));
    label(42,458,431,33,small,muted,false,L"#%04u  ·  %ls  ·  %ls  ·  %d天%d小时",
          p->uid,species[p->species],traits[p->trait],(int)(p->age/DAY),(int)(p->age/3600%24));
    COLORREF gold=RGB(255,205,104);
    if (xp.required)
        label(42,497,426,32,small,gold,false,L"Lv.%d    经验  %lld / %lld",xp.level,xp.earned,xp.required);
    else
        label(42,497,426,32,small,gold,false,L"Lv.%d    已满级",xp.level);
    int fill = xp.required ? (int)(xp.earned*398/xp.required) : 398;
    rect(42,534,398,7,navy,7);
    if(fill) rect(42,534,fill,7,gold,7);
    const WCHAR *attr[]={L"饱食",L"健康",L"心情",L"亲密"};
    int val[]={p->full,p->health,p->mood,p->bond};
    for(int j=0;j<4;j++){
        int x=492+(j%2)*230, y=418+(j/2)*70;
        label(x,y,83,34,small,muted,false,L"%ls",attr[j]);
        label(x+139,y,52,34,normal,white,true,L"%d",val[j]);
        rect(x,y+42,190,7,navy,7);
        if(val[j]) rect(x,y+42,val[j]*190/100,7,mint,7);
    }
    if (p->uid==g.journal.newborn && p->health>1)
        label(36,573,888,40,small,mint,true,L"刚刚孵化    ·    上滑查看特征");
    else if (p->health==1)
        label(36,573,888,40,small,RGB(255,204,134),true,L"休眠中   ·   剩余 %d 小时 %d 分钟   ·   回鱼缸双击它，用 1 份健康鱼饵唤醒",
              (SLEEP_LIMIT-p->slept)/3600,(SLEEP_LIMIT-p->slept)/60%60);
    else label(36,573,888,40,small,muted,true,
          g.tank.count > 1 ? L"左右滑动切换宠物    ·    上滑查看资料    ·    下滑返回    ·    双击观赏"
                           : L"上滑查看资料    ·    下滑返回    ·    双击观赏");
}
#include "breeding.h"
#include "journal.h"
#include "fusion.h"
static void draw_page(void) {
    count = 0;
    SetBkMode(screen, TRANSPARENT);
    if (page==FUSION) { draw_fusion(); return; }
    if (page==BOOK) { book_page(); return; }
    if (page==ARCADE) {
        rect(0,0,960,640,RGB(7,16,27),0);
        rect(204,144,552,352,RGB(34,75,90),28);
        rect(206,146,548,348,RGB(13,32,48),26);
        rect(423,204,114,64,mint,48);
        rect(440,232,30,8,navy,4);
        rect(451,221,8,30,navy,4);
        rect(493,238,11,11,navy,11);
        rect(509,222,11,11,navy,11);
        label(220,298,520,52,title,white,true,L"小游戏");
        label(220,360,520,38,normal,mint,true,L"暂未开放");
        label(220,429,520,35,small,muted,true,L"轻点或下滑返回展示台");
        return;
    }
    if (page == BAIT) {
        bait_options();
        return;
    }
    if (page == SHOP) {
        shop();
        return;
    }
    if (page == GALLERY) {
        rect(0,0,960,640,RGB(7,16,27),0);
        pedestal(slide);
        gallery_info();
        return;
    }
    if (page == MODEL) {
        pedestal(0);
        return;
    }
    if (page == TANK) {
        BITMAPINFO bi = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                       .biWidth = 2*WIDTH,
                                       .biHeight = -2*HEIGHT,
                                       .biPlanes = 1,
                                       .biBitCount = 32}};
        StretchDIBits(screen, 0, 0, 960, 640, 0, 0, 2*WIDTH, 2*HEIGHT, water_frame(), &bi, DIB_RGB_COLORS,
                      SRCCOPY);
        for (int k = 0; k < FOOD_BATCHES; k++)
            for (int i = 0; i < GRAINS; i++) {
                Grain z = food.batch[k].grain[i];
                if (z.live && food.batch[k].age_ms >= z.delay) {
                    int x = z.x * 2 - g.tank.camera.x * 2 / UNIT;
                    int y = z.y * 2 - g.tank.camera.y * 2 / UNIT;
                    int r = z.radius;
                    if (z.bite_ms>BITE_MS/2)
                        r=max(1,r*(BITE_MS-z.bite_ms)/(BITE_MS/2));
                    COLORREF tint=bait_color[food.batch[k].type];
                    rect(x-r, y-r, 2*r, 2*r, tint, 2*r);
                    if (r<=1) continue;
                    rect(x-r, y-r, 2*r-2, 2*r-2, RGB((GetRValue(tint)+255)/2,(GetGValue(tint)+255)/2,(GetBValue(tint)+255)/2), 2*r);
                    rect(x-2, y-2, 2, 2, RGB(255, 248, 198), 2);
                }
            }
        // Leave the aquarium unobstructed unless every pet has left the viewport.
        int nearest = 0, distance = INT_MAX;
        bool visible = false;
        for (int i = 0; i < g.tank.count; i++) {
            const FishInstance *f = g.tank.fish + i;
            int x = (f->x - g.tank.camera.x) / UNIT;
            int y = (f->y - g.tank.camera.y) / UNIT;
            if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT)
                visible = true;
            int d = abs(x - WIDTH / 2) + abs(y - HEIGHT / 2);
            if (d < distance) {
                nearest = i;
                distance = d;
            }
        }
        aquarium_marks();
        ripple();
        int child=pet_by_id(g.journal.newborn);
        if (child>=0 && !preview.active) {
            Pet *baby=&g.pet[child];
            WCHAR message[80];
            swprintf(message,80,L"%ls孵化了   ·   体色 %ls    鳍色 %ls",species[baby->species],
                     tones[gene(baby->genes,BODY)],tones[gene(baby->genes,FIN)]);
            button(212,135+(int)(3*sinf((float)(now%3000)*.0020944f)),536,41,message,true);
        }
        if (!g.tank.count) {
            button(373,360,214,40,L"图鉴",false);
            label(220,218,520,50,normal,muted,true,g.hatch?L"正在等待幼鱼孵化":L"鱼缸里还没有宠物");
            button(g.stored?258:373,290,214,4,L"水族商店",true);
            if (g.stored) button(488,290,214,28,L"收纳箱",false);
        } else if (!visible && !preview.active)
            button(363, 290, 234, 200 + nearest, L"定位最近的宠物", false);
        if (menu) {
            label(32, 16, 350, 46, title, white, false, L"CyberFish");
            label(32, 60, 620, 32, small, muted, false,
                  L"方向键移动视角   ·   双击投喂   ·   长按空白吸引宠物");
            if (testing) label(770,12,180,46,normal,mint,true,L"%d 金币",g.coins);
            else label(650, 17, 290, 44, normal, mint, true, L"%d / %d 只     %d 金币", g.tank.count, TANK_CAPACITY,
                  g.coins);
            if (!g.drops && g.journal.bank<BANK_UNIT) label(32, 561, 900, 36, small, muted, false, L"当前 %ls鱼饵    ·    普通 × %d    营养 × %d    健康 × %d",
                  diet[g.meal], g.stock[0], g.stock[1], g.stock[2]);
        }
        draw_gold();
    } else {
        rect(0, 0, 960, 640, RGB(7, 16, 27), 0);
        const WCHAR *head[] = {L"",         L"我的宠物", L"水族商店", L"收纳箱",
                               L"繁殖中心", L"宠物资料", L"",         L"修改昵称"};
        label(38, 24, 400, 54, title, white, false, L"%ls", head[page]);
        if (page!=BOXPAGE || !box_drag.held)
            label(page == PROFILE ? 690 : 520, 24, 250, 54, normal, mint, true, L"%d 金币", g.coins);
        if (page == PAIR || page == BOXPAGE) label(762,24,170,54,small,muted,true,L"上区下滑返回");
        else if (page != PROFILE)
            button(794, 24, 130, 1, L"返回", false);
        if (page == PROFILE) {
            Pet *p = g.pet + selected;
            label(42, 90, 870, 56, title, mint, false, L"%ls   ·   Lv.%d", name(p), level(p));
            label(42, 145, 880, 40, normal, muted, false,
                  L"%ls    #%04u     %ls    %d 天 %d 小时    %lld XP", species[p->species], p->uid,
                  traits[p->trait], (int)(p->age / DAY), (int)(p->age / 3600 % 24), p->xp);
            Experience xp = experience(p);
            COLORREF gold = RGB(255, 205, 104);
            if (xp.required)
                label(44, 191, 840, 34, small, gold, false,
                      L"升级经验    %lld / %lld     ·     距离 Lv.%d 还需 %lld XP",
                      xp.earned, xp.required, xp.level + 1, xp.required - xp.earned);
            else
                label(44, 191, 840, 34, small, gold, false, L"升级经验    已满级");
            int fill = xp.required ? xp.earned * 834 / xp.required : 834;
            rect(44, 233, 834, 10, navy, 8);
            if (fill)
                rect(44, 233, fill, 10, gold, 8);
            int data[] = {p->full, p->health, p->mood, p->bond};
            const WCHAR *attr[] = {L"饱食", L"健康", L"心情", L"亲密"};
            for (int j = 0; j < 4; j++) {
                int x = 44 + j % 2 * 448, y = 256 + j / 2 * 83;
                label(x, y, 382, 44, normal, white, false, L"%ls   %d / 100", attr[j], data[j]);
                rect(x, y + 50, 386, 9, navy, 8);
                if (data[j])
                    rect(x, y + 50, data[j] * 386 / 100, 9, mint, 8);
            }
            feature_row(p->genes,44,413,287);
            label(44, 462, 890, 40, small, muted, false,
                  L"繁殖冷却   %d 分钟",
                  (int)(max(0LL, p->cooldown - g.stamp) + 59) / 60);
            int actions=4+!!g.stored;
            int action_width=(850-(actions-1)*14)/actions;
            int step = action_width + 14;
            button(44, 515, action_width, 9, L"收纳", false);
            if (g.stored)
                button(44 + step, 515, action_width, 12, L"交换宠物", false);
            button(44 + (g.stored ? 2 : 1) * step, 515, action_width, 10, L"改名", false);
            button(44+(2+!!g.stored)*step,515,action_width,25,xp.required?L"金币升级":L"已满级",xp.required && p->health>1);
            button(44+(actions-1)*step,515,action_width,45,L"售卖",false);
            label(0, 591, 960, 38, small, muted, true, L"下拉返回展示台");
        } else if (page == RENAME) {
            label(44, 136, 880, 50, normal, muted, false, L"键入新名称，回车确认，留空恢复品种名");
            label(44, 240, 880, 70, title, mint, false, L"%ls_", editing);
            button(44, 365, 200, 11, L"确认", true);
        } else if (page == PAIR) {
            draw_pairing();
        } else if (page==BOXPAGE) {
            draw_box();
        }
    }
}
static void fade_gallery_info(float opacity) {
    if (opacity <= 0.f) return;
    HDC dst = screen;
    HBITMAP layer = CreateCompatibleBitmap(dst,960,640);
    HDC overlay = CreateCompatibleDC(dst);
    HGDIOBJ old = SelectObject(overlay,layer);
    BitBlt(overlay,0,0,960,640,dst,0,0,SRCCOPY);
    screen = overlay;
    SetBkMode(screen,TRANSPARENT);
    gallery_info();
    count = 0; // Fading controls are not interactive.
    screen = dst;
    BLENDFUNCTION blend = {AC_SRC_OVER,0,(BYTE)lroundf(opacity*255.f),0};
    AlphaBlend(dst,0,0,960,640,overlay,0,0,960,640,blend);
    SelectObject(overlay,old);
    DeleteDC(overlay);
    DeleteObject(layer);
}
static void draw_zoom(void) {
    count = 0;
    float z = zoom_fraction();
    rect(0,0,960,640,RGB(7,16,27),0);
    pedestal((int)(slide * (1.f-z)));
    // Clear the lower third before the model expands into the text area.
    float opacity = max(0.f, 1.f - z*3.f);
    fade_gallery_info(opacity);
}
static void test_controls(void) {
    enum { W=176, GAP=12, X=(960-3*W-2*GAP)/2 };
    button(X,8,W,50,L"F8  +1 天",false);
    button(X+W+GAP,8,W,51,L"+1 小时",false);
    button(X+2*(W+GAP),8,W,30,L"获取金币",false);
}
static void draw_preview(void) {
    int target = page;
    bool saved_menu = menu;
    page = TANK;
    menu = false;
    draw_page();
    HDC dst = screen;
    HDC layer = CreateCompatibleDC(dst);
    BITMAPINFO bi = {.bmiHeader = {.biSize=sizeof(BITMAPINFOHEADER),.biWidth=960,
        .biHeight=-640,.biPlanes=1,.biBitCount=32}};
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(dst,&bi,DIB_RGB_COLORS,&bits,NULL,0);
    if (layer && bmp) {
        HGDIOBJ old = SelectObject(layer,bmp);
        screen = layer;
        // Stagger the two sets of labels so they never overlap.
        if (preview.stage < .45f && (preview.tank_menu || testing)) {
            menu = preview.tank_menu;
            draw_page();
            if (testing) test_controls();
            BYTE alpha = (BYTE)lroundf(255.f*(1.f-preview.stage/.45f));
            BLENDFUNCTION ui = {AC_SRC_OVER,0,alpha,0};
            AlphaBlend(dst,0,0,960,640,layer,0,0,960,640,ui);
        }
        page = GALLERY;
        rect(0,0,960,640,RGB(7,16,27),0);
        pedestal(0);
        screen = dst;
        BYTE tank_alpha = (BYTE)lroundf(255.f*(1.f-preview.stage));
        BLENDFUNCTION blend = {AC_SRC_OVER,0,tank_alpha,0};
        AlphaBlend(layer,0,0,960,640,dst,0,0,960,640,blend);
        GdiFlush();
        paint_mesh(bits,640,preview_mesh,preview.x,preview.y,preview.scale,960,false);
        BitBlt(dst,0,0,960,640,layer,0,0,SRCCOPY);
        SelectObject(layer,old);
        fade_gallery_info((preview.stage-.55f)/.45f);
    }
    menu = saved_menu;
    if (bmp) DeleteObject(bmp);
    if (layer) DeleteDC(layer);
    page = target;
    count = 0;
}
static void prize_dialog(void) {
    const Pet *p=&g.box_prize;
    float t=min(1.f,(now-box_started-PRIZE_SHOW)/(float)(PRIZE_READY-PRIZE_SHOW));
    float rise=(1-t)*(1-t);
    int y=58+(int)(rise*70);
    count=0;
    dim_overlay((BYTE)(190*(1-rise)));
    rect(150,y,660,524,RGB(81,155,167),34);
    rect(152,y+2,656,520,RGB(12,29,46),32);
    label(180,y+14,600,50,title,RGB(255,218,115),true,L"开出了 %ls",species[p->species]);
    enum { H=242 };
    static DWORD canvas[H][960];
    for (int j=0;j<H;j++) for (int x=152;x<808;x++) {
        float a=(x-480)/322.f,b=(j-H/2)/121.f;
        int glow=(int)(max(0.f,1-a*a-b*b)*45);
        canvas[j][x]=0x0c1d2e + glow*0x101;
    }
    int size=(int)(stage_size(p->species,p->genes)*(.92f-.5f*rise));
    paint_mesh(canvas,H,image,480,H/2,size,310,false);
    BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=960,.biHeight=-H,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    SetDIBitsToDevice(screen,152,y+66,656,H,152,0,0,H,canvas,&bi,DIB_RGB_COLORS);
    label(170,y+309,620,34,small,muted,true,L"Lv.1    ·    %ls    ·    鱼缸空位 %d",traits[p->trait],
          TANK_CAPACITY-g.tank.count-!!g.hatch);
    feature_row(p->genes,185,y+358,201);
    if (t>=1) {
        WCHAR sell[48];
        swprintf(sell,48,L"卖掉   +%d 金币",SALE_PRICE);
        button(186,y+436,284,SELL_PRIZE,sell,false);
        button(490,y+436,284,KEEP_PRIZE,L"加入鱼缸",true);
    }
}
static void draw(void) {
    if (preview.active) {
        draw_preview();
        return;
    }
    if (transitioning) {
        draw_zoom();
        return;
    }
    if (sheet_visible()) {
        int target = page;
        page = GALLERY;
        draw_page();
        page = PROFILE;
        POINT origin;
        SetViewportOrgEx(screen, 0, SHEET_H-sheet_height, &origin);
        draw_page();
        rect(0, 0, 960, 2, RGB(34, 65, 80), 0);
        SetViewportOrgEx(screen, origin.x, origin.y, NULL);
        page = target;
        count = 0;
        return;
    }
    draw_page();
    if (page == MODEL) return;
    if (testing && page == TANK)
        test_controls();
    if (sale_uid || upgrade_open || memory_index>=0) { care_window(); return; }
    if (g.box_prize.uid && now-box_started>=PRIZE_SHOW) prize_dialog();
    if (effects_active()) draw_effects();
    if (now < until && !box_drag.held) {
        int message_y=(page==BOXPAGE || page==PROFILE)?25:105;
        rect(237,message_y,486,52,RGB(23,64,72),18);
        label(237,message_y,486,52,small,white,true,L"%ls",note);
    }
}
// Keep the outgoing frame intact while the destination continues to animate.
// The menu moves vertically over a dimmed, slower-moving pet showcase.
static void panel_frame(HDC dst,HDC live,HDC previous,int elapsed) {
    float t=min(1.f,elapsed/(float)PANEL_MS);
    float u=t*t*(3.f-2.f*t);
    float cover=panel.entering?u:1.f-u;
    HDC gallery=panel.entering?previous:live;
    HDC menu_dc=panel.entering?live:previous;
    int seam=640-(int)lroundf(640*cover);
    int drift=(int)lroundf(64*cover);
    if (seam>0) {
        PatBlt(dst,0,0,960,seam,BLACKNESS);
        BYTE alpha=(BYTE)lroundf(255-135*cover);
        AlphaBlend(dst,0,0,960,seam,gallery,0,drift,960,seam,
                   (BLENDFUNCTION){AC_SRC_OVER,0,alpha,0});
    }
    if (seam<640) {
        BitBlt(dst,0,seam,960,640-seam,menu_dc,0,0,SRCCOPY);
        if (seam>0) {
            SetDCPenColor(dst,RGB(41,84,99));
            HGDIOBJ old=SelectObject(dst,GetStockObject(DC_PEN));
            MoveToEx(dst,0,seam,NULL);
            LineTo(dst,960,seam);
            SelectObject(dst,old);
        }
    }
}
static void advance_test_time(int seconds) {
    now = GetTickCount64();
    if (!testing) {
        notice("请打开 CyberFishTest.exe 使用 F8");
        return;
    }
    int64_t real = (int64_t)time(NULL);
    int64_t start = real + offset;
    if (start < g.stamp)
        start = g.stamp;
    offset = start + seconds - real;
    advance_world(start + seconds);
    const WCHAR *step=seconds==DAY?L"1 天":L"1 小时";
    if (!g.tank.count) swprintf(note,96,L"已推进 %ls，鱼缸目前为空",step);
    else swprintf(note,96,L"已推进 %ls  ·  首只宠物 %d 天 %d 小时  ·  %d 金币",
                  step,(int)(g.pet[0].age/DAY),(int)(g.pet[0].age/3600%24),g.coins);
    until = now + 2600;
    save();
}
static void offer_sale(uint32_t uid) {
    if (sale_index(&g,uid)<0) return;
    sale_uid=uid;
    count=0;
    until=0;
}
static void action(int id) {
    if (box_busy()) {
        if (!prize_ready() ||
            (id!=KEEP_PRIZE && id!=SELL_PRIZE)) return;
        Game next=g;
        const char *error=resolve_box(&next,id==KEEP_PRIZE);
        if (error) { notice(error); return; }
        if (!write_save(&next)) { notice("保存失败，请重新选择"); return; }
        g=next;
        count=prize_press=0;
        box_closes=now+LID_CLOSE;
        if (id==KEEP_PRIZE) notice("已加入鱼缸");
        else swprintf(note,sizeof note/sizeof *note,L"已卖掉   +%d 金币",SALE_PRICE);
        until=now+850;
        return;
    }
    if (sale_uid) {
        uint32_t uid=sale_uid;
        sale_uid=0;
        count=0;
        if (id!=46) return;
        const char *error=sell_pet(&g,uid);
        if (error) { notice(error); return; }
        if (page==PROFILE) show(GALLERY);
        else scroll_box(box_scroll);
        swprintf(note,96,L"已售出 #%04u    ·    +%d 金币",uid,SALE_PRICE);
        until=now+2600;
        save();
        return;
    }
    if (page==PROFILE && id==45) {
        offer_sale(g.pet[selected].uid);
        return;
    }
    if (page==FUSION && (id==47 || id==48)) {
        if (pairing.stored!=(id==48)) {
            pairing.stored=id==48;
            int previous=pairing.scroll;
            scroll_cards(pairing.other_scroll);
            pairing.other_scroll=previous;
        }
        return;
    }
    if (page==FUSION && id==44) {
        const char *error=fuse_pets(&g,pairing.slot);
        if (error) notice(error);
        else {
            selected=g.tank.count-1;
            show(GALLERY);
            notice("合成成功   ·   新宠物已入缸");
            save();
        }
        return;
    }
    if (page==TANK && id==30 && testing) {
        if (g.coins>INT_MAX-TEST_GOLD-10000) { notice("金币已满"); return; }
        g.coins+=TEST_GOLD;
        notice("测试模式   ·   +1000 金币");
        save();
        return;
    }
    if (page==PROFILE && id==25) {
        quoted_cost=upgrade_price(&g.pet[selected]);
        if (!quoted_cost) notice("已经满级");
        else if (g.pet[selected].health==1) notice("请先唤醒宠物");
        else { upgrade_open=true; count=0; until=0; }
        return;
    }
    if (page==PROFILE && upgrade_open && (id==26 || id==27)) {
        upgrade_open=false;
        count=0;
        if (id==27) {
            const char *error=quoted_cost==upgrade_price(&g.pet[selected]) ? upgrade(&g,selected) : "费用已变，请重新确认";
            if (error) notice(error);
            else {
                record_level(selected,0);
                save();
            }
        }
        return;
    }
    if (page==TANK && !g.tank.count && (id==4 || id==28)) {
        swapping=false;
        show(id==4?SHOP:BOXPAGE);
        return;
    }
    if (page==PAIR && id==24) {
        const char *error=breed(&g,pairing.slot[0],pairing.slot[1]);
        if (error) notice(error);
        else {
            pairing.slot[0]=pairing.slot[1]=-1;
            save();
        }
        return;
    }
    if (id == 50 || id == 51) {
        advance_test_time(id==50?DAY:3600);
        return;
    }
    const char *err = NULL;
    if (id == 1) {
        if (!g.tank.count) show(TANK);
        else if (page == MODEL || subpage(page))
            show(GALLERY);
        else if (page == RENAME || page == BOXPAGE)
            show(PROFILE);
        else if (page == GALLERY)
            start_preview(TANK);
        else if (page == PROFILE && from_gallery)
            settle_sheet(GALLERY);
        else
            show(TANK);
        return;
    }
    if (id == 13 || id == 14) {
        flip(id == 13 ? -1 : 1);
        return;
    }
    if (box_slot(product) && id==OPEN_BLIND_BOX) {
        Game next=g;
        err=buy_blind_box(&next);
        if (err) { notice(err); return; }
        if (!write_save(&next)) { notice("保存失败，未扣除金币"); return; }
        g=next;
        box_started=now;
        box_closes=until=0;
        slide=slide_left=count=prize_press=receipt.view=0;
        return;
    }
    if (page == SHOP && id == 16 && !box_slot(product)) {
        bool unlock=!species_unlocked(&g,product);
        err = buy(&g, product);
        if (err) {
            receipt.view=0;
            notice(err);
        } else {
            purchased(1,unlock);
            save();
        }
        return;
    }
    if (id == 15) {
        settle_sheet(PROFILE);
        return;
    }
    if (id == 12) {
        if (g.pet[selected].health==1) { notice("休眠中，请先用健康鱼饵唤醒"); return; }
        swapping = true;
        show(BOXPAGE);
        return;
    }
    if (page == BOXPAGE && id == 6) {
        swapping = !swapping;
        return;
    }
    if (page==BOOK) { book_action(id); return; }
    if (id==40 && (page==GALLERY || page==TANK)) {
        section=CATALOG;
        leaf=g.tank.count?g.pet[selected].species:0;
        show(BOOK);
        return;
    }
    if (id==41 && page==TANK) {
        int child=pet_by_id(g.journal.newborn);
        g.journal.newborn=0;
        if (child>=0) { selected=child; start_preview(GALLERY); }
        save();
        return;
    }
    if (page==GALLERY && id==43) { show(FUSION); return; }
    if (page==GALLERY && id==31) { show(ARCADE); return; }
    if (page == GALLERY && (id == 4 || id == 5 || id == 17)) {
        if (id == 17) bait=g.meal;
        show(id == 4 ? SHOP : id == 5 ? PAIR : BAIT);
        return;
    }
    if (id >= 200) {
        selected = id - 200;
        id = 7;
    }
    if (id == 7) {
        focus_pet();
        show(TANK);
        menu = false;
        return;
    }
    if (id == 8 && page == GALLERY) {
        if (!transitioning) {
            angle = sine_mdeg(gallery_time * 30) * 22000 / 16384;
            return_angle = angle;
        }
        show(MODEL);
        return;
    }
    if (id == 9) {
        err = transfer(&g, selected);
        if (!err)
            show(GALLERY);
    }
    if (id == 10) {
        editing[0] = 0;
        show(RENAME);
        return;
    }
    if (id == 11) {
        wcscpy((WCHAR *)g.pet[selected].name, editing);
        show(PROFILE);
    }
    if (page == BAIT && (id == 20 || id == 21 || id == 23)) {
        if (id == 23) {
            if (g.stock[bait] && g.meal!=bait) { g.meal=bait; save(); }
            return;
        }
        int boxes = bait_boxes[id-20];
        int portions = boxes * PORTIONS_PER_BOX;
        int cost = boxes * bait_price[bait];
        if (g.coins < cost) {
            receipt.view=0;
            notice("金币不足");
            return;
        }
        if (g.stock[bait]>INT_MAX-portions) {
            receipt.view=0;
            notice("库存已满");
            return;
        }
        g.coins-=cost;
        g.stock[bait]+=portions;
        g.meal=bait;
        purchased(portions,false);
        save();
        return;
    }
    if (id >= 100) {
        int i = id - 100;
        if (page == BOXPAGE) {
            if (swapping) {
                if (!swap_pet(&g, selected, i))
                    err = "交换失败";
                else
                    show(PROFILE);
            } else {
                bool empty=!g.tank.count;
                err=transfer(&g,i+g.tank.count);
                if (empty && !err) { selected=0; show(TANK); focus_pet(); }
            }
        }
    }
    if (err)
        notice(err);
    else {
        notice("已更新");
        save();
    }
}
static int width = 960, height = 640, left, top;
static int button_at(int x,int y) {
    for (int i=0;i<count;i++)
        if (PtInRect(&buttons[i].r,(POINT){x,y})) return buttons[i].id;
    return 0;
}
static void click(int x, int y) {
    hide=now+5000;
    dragged=false;
    pressed_button=button_at(x,y);
    dx=x;
    swipe_y=y;
    if (page==BOXPAGE) {
        box_origin=box_scroll;
        box_drag.pressed=GetTickCount64();
        box_drag.x=x;
        box_drag.y=y;
        box_drag.held=false;
        int i=pressed_button-100;
        box_drag.uid=i>=0 && i<g.stored?g.pet[g.tank.count+i].uid:0;
        down=1;
        return;
    }
    if (page==PAIR || page==FUSION) {
        pair_press(x,y);
        return;
    }
    if (page==BOOK && section==LOGBOOK) log_origin=log_offset;
    if (stage_page(page) || page==PROFILE || page==ARCADE || page==BOOK) {
        down=1;
        drag_origin=slide;
        slide_left=0;
        return;
    }
    if (pressed_button) {
        action(pressed_button);
        return;
    }
    if (page == MODEL) {
        down = 1;
        dx = x;
        swipe_y = y;
        base = angle;
        demo.consumed = demo.active || demo.fade > 0;
        demo.pressed = GetTickCount64();
        return;
    }
    if (page != TANK)
        return;
    int i=fish_at(x,y);
    tap.pressed=i<0 ? 0 : g.pet[i].uid;
    tap.coin=gold_at(x,y);
    tap.drop=drop_at(x,y);
    touch.start=touch.last_move=GetTickCount64();
    touch.held=false;
    touch.fright=0;
    touch.x=x; touch.y=y;
    down=1;
}
static HFONT font(int h, int bold) {
    return CreateFontW(-h, 0, 0, 0, bold, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                       L"Microsoft YaHei UI");
}
// Persistent logical-resolution buffers. Resize only changes the destination
// rectangle. Keep the last complete gallery/menu frame for reverse motion.
typedef struct { HDC dc; HBITMAP bitmap; HGDIOBJ original; } PaintSurface;
static PaintSurface surfaces[3];
static void release_surface(PaintSurface *s) {
    if (s->original) SelectObject(s->dc,s->original);
    if (s->bitmap) DeleteObject(s->bitmap);
    if (s->dc) DeleteDC(s->dc);
    *s=(PaintSurface){0};
}
static HDC surface_dc(int slot,HDC dst) {
    PaintSurface *s=&surfaces[slot];
    if (s->dc) return s->dc;
    s->dc=CreateCompatibleDC(dst);
    s->bitmap=CreateCompatibleBitmap(dst,960,640);
    if (s->dc && s->bitmap) s->original=SelectObject(s->dc,s->bitmap);
    if (!s->original) release_surface(s);
    return s->dc;
}
static LRESULT CALLBACK events(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    int x = (GET_X_LPARAM(lp) - left) * 960 / width, y = (GET_Y_LPARAM(lp) - top) * 640 / height;
    switch (msg) {
    case WM_CREATE:
        normal = font(23, 500);
        title = font(33, 700);
        small = font(19, 400);
        last = GetTickCount64();
        box_closes=0;
        if (g.box_prize.uid) {
            product=BOX_SLOT;
            box_started=last-PRIZE_READY;
            show(SHOP);
        } else show(TANK);
        frame(w);
        hide = now + 5000;
        SetTimer(w, 1, 16, NULL);
        return 0;
    case WM_TIMER:
        if ((page==TANK || page==SHOP) && !panel.active && !preview.active && IsIconic(w)) {
            if (GetTickCount64()-last>=80) frame(w);
        } else if ((box_busy() && !prize_ready()) || page==TANK || panel.active || effects_active() || slide_left ||
                   (down && stage_page(page)) || preview.active || transitioning ||
                   sheet_visible() || demo.active || GetTickCount64()-last>=45)
            frame(w);
        return 0;
    case WM_SIZE:
        width = max(3, min((int)LOWORD(lp), (int)HIWORD(lp) * 3 / 2));
        height = width * 2 / 3;
        left = (LOWORD(lp) - width) / 2;
        top = (HIWORD(lp) - height) / 2;
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (panel.active || sheet_left || preview.active) return 0;
        if (x < 0 || x >= 960 || y < 0 || y >= 640)
            return 0;
        // The second half of a double-click on Keep may arrive after the
        // lid closes, when the same coordinates would purchase another draw.
        if (msg==WM_LBUTTONDBLCLK && box_slot(product) && button_at(x,y)==OPEN_BLIND_BOX) return 0;
        if (box_busy()) {
            prize_press=button_at(x,y);
            if (prize_press==KEEP_PRIZE || prize_press==SELL_PRIZE) SetCapture(w);
            return 0;
        }
        if (memory_index>=0) {
            finish_memory();
            frame(w);
            return 0;
        }
        if (down) return 0;
        if (sale_uid || upgrade_open) {
            int id=button_at(x,y);
            if (id==26 || id==27 || id==46) action(id);
            frame(w);
            return 0;
        }
        tap.double_tap=msg==WM_LBUTTONDBLCLK;
        if (page==TANK) {
            bool second=tap.double_tap || (tap.pending && GetTickCount64()<=tap.deadline &&
                         abs(tap.x-x)<28 && abs(tap.y-y)<28);
            tap.pending=0;
            if (gold_at(x,y)) click(x,y);
            else if (second && gold_fx.amount && now-gold_fx.collected<=GetDoubleClickTime() &&
                     abs(x-gold_fx.pickup.x)<=28 && abs(y-gold_fx.pickup.y)<=28) return 0;
            else if (second && !button_at(x,y)) tank_double(x,y);
            else if (!second) click(x,y);
        } else click(x,y);
        if (down)
            SetCapture(w);
        frame(w);
        UpdateWindow(w);
        return 0;
    case WM_MOUSEWHEEL:
        if (sale_uid) return 0;
        if (page==BOOK && section==LOGBOOK && !down && !panel.active) {
            scroll_log(log_offset-GET_WHEEL_DELTA_WPARAM(wp)*LOG_ROW*2/WHEEL_DELTA);
            InvalidateRect(w,NULL,FALSE);
            return 0;
        }
        if (page==BOXPAGE && !down) {
            scroll_box(box_scroll-GET_WHEEL_DELTA_WPARAM(wp)*ROW_H/WHEEL_DELTA);
            InvalidateRect(w,NULL,FALSE);
            return 0;
        }
        if (!panel.active && (page==PAIR || page==FUSION) && !down) {
            scroll_cards(pairing.scroll-GET_WHEEL_DELTA_WPARAM(wp)*ROW_H/WHEEL_DELTA);
            InvalidateRect(w,NULL,FALSE);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (prize_press && button_at(x,y)!=prize_press) prize_press=0;
        if (page==BOXPAGE && down) {
            box_hold(GetTickCount64());
            box_drag.x=x;
            box_drag.y=y;
            if (box_drag.held) {
                InvalidateRect(w,NULL,FALSE);
                return 0;
            }
            int dy=y-swipe_y;
            if (abs(x-dx)>=10 || abs(dy)>=10) dragged=true;
            if (dragged && swipe_y>=BOX_TOP) {
                scroll_box(box_origin-dy);
                InvalidateRect(w,NULL,FALSE);
            }
            return 0;
        }
        if (page==TANK && down && !tap.coin && !tap.pressed && tap.drop<0) {
            uint64_t tick=GetTickCount64();
            int delta=abs(x-touch.x)+abs(y-touch.y);
            if (delta>12 && (uint64_t)delta>(tick-touch.last_move+1)*2) touch.fright=tick+450;
            touch.x=x; touch.y=y; touch.last_move=tick;
            if (tick<touch.fright) attract(-1);
        }
        if ((page==PAIR || page==FUSION) && down) {
            pair_move(x,y);
            InvalidateRect(w,NULL,FALSE);
            return 0;
        }
        if (down && (abs(x-dx) >= 10 || abs(y-swipe_y) >= 10))
            dragged = true;
        if (down && dragged && page==BOOK && section==LOGBOOK && swipe_y>=160) {
            scroll_log(log_origin+swipe_y-y);
            InvalidateRect(w,NULL,FALSE);
            return 0;
        }
        if (down && dragged && !transitioning && (page == PROFILE || page == GALLERY)) {
            int dy = abs(y-swipe_y) > abs(x-dx) ? y-swipe_y : 0;
            sheet_height = page == PROFILE ? SHEET_H-max(0,min(SHEET_H,dy)) : max(0,min(SHEET_H,-dy));
        }
        if (down && stage_page(page)) {
            int delta=abs(x-dx)>abs(y-swipe_y) ? x-dx : 0;
            slide=stage_count()>1 ? max(-PAGE_STEP,min(PAGE_STEP,drag_origin+delta)) : 0;
        }
        else if (down && page == MODEL && dragged && !demo.consumed && !transitioning)
            angle = ((base + (x - dx) * 375) % 360000 + 360000) % 360000;
        return 0;
    case WM_LBUTTONUP:
        if (box_busy()) {
            int id=prize_press;
            prize_press=0;
            if (GetCapture()==w) ReleaseCapture();
            if (id && id==button_at(x,y)) action(id);
            frame(w);
            return 0;
        }
        if (page==BOXPAGE && down) {
            box_hold(GetTickCount64());
            bool held=box_drag.held;
            box_drag.held=false;
            int dy=y-swipe_y;
            down=0;
            if (GetCapture()==w) ReleaseCapture();
            if (held) {
                if (sale_target(x,y)) offer_sale(box_drag.uid);
            } else if (dy>=64 && dy>abs(x-dx) && (swipe_y<BOX_TOP || box_origin==0))
                action(1);
            else if (!dragged && abs(dy)<10 && abs(x-dx)<10 &&
                     pressed_button && button_at(x,y)==pressed_button)
                action(pressed_button);
            frame(w);
            return 0;
        }
        if (page==BOOK && down) {
            down=0;
            if (GetCapture()==w) ReleaseCapture();
            int sx=x-dx,sy=y-swipe_y;
            if (section==LOGBOOK && swipe_y>=160) scroll_log(log_origin-sy);
            else if (sy>=64 && sy>abs(sx)) action(1);
            else if (abs(sx)>=64 && abs(sx)>abs(sy)) turn_leaf(sx<0?1:-1);
            else if (!dragged && pressed_button && pressed_button==button_at(x,y)) book_action(pressed_button);
            frame(w);
            return 0;
        }
        if (page==ARCADE && down) {
            down=0;
            if (GetCapture()==w) ReleaseCapture();
            if ((!dragged && abs(x-dx)<10 && abs(y-swipe_y)<10) ||
                (y-swipe_y>=64 && y-swipe_y>abs(x-dx))) action(1);
            frame(w);
            return 0;
        }
        if (page==TANK && down) {
            tank_release(x,y);
            if (GetCapture()==w) ReleaseCapture();
            frame(w);
            return 0;
        }
        if ((page==PAIR || page==FUSION) && down) {
            pair_release(x,y);
            if (GetCapture()==w) ReleaseCapture();
            frame(w);
            return 0;
        }
        // A release can cross the threshold between two WM_TIMER messages.
        if (down && page == MODEL)
            trigger_swim(GetTickCount64());
        if (down && page == MODEL && demo.consumed) {
            down = 0;
            if (GetCapture()==w) ReleaseCapture();
            return 0;
        }
        if (down && page == MODEL && tap.double_tap && !dragged && abs(x-dx)<10 && abs(y-swipe_y)<10) {
            if (GetCapture()==w) ReleaseCapture();
            action(1);
            frame(w);
            return 0;
        }
        if (down && page == PROFILE) {
            int dy = y-swipe_y;
            down = 0;
            if (GetCapture()==w) ReleaseCapture();
            if (dy >= 64 && dy > abs(x-dx))
                action(1);
            else if (!dragged && abs(dy)<10 && abs(x-dx)<10 && pressed_button)
                action(pressed_button);
            else
                settle_sheet(PROFILE);
            frame(w);
            return 0;
        }
        if (down && stage_page(page)) {
            int delta = x-dx, vertical = y-swipe_y;
            down=0;
            if (vertical>=64 && vertical>abs(delta))
                action(1);
            else if (page==GALLERY && vertical<=-64 && -vertical>abs(delta))
                action(15);
            else if (page == GALLERY && sheet_height)
                settle_sheet(GALLERY);
            else if (abs(delta) >= 64 && abs(delta) > abs(vertical) && stage_count()>1) {
                slide=max(-PAGE_STEP,min(PAGE_STEP,drag_origin+delta));
                flip(delta < 0 ? 1 : -1);
            }
            else if (!dragged && abs(delta)<10 && abs(vertical)<10 && pressed_button && button_at(x,y)==pressed_button) {
                settle_slide();
                action(pressed_button);
            }
            else if (page == GALLERY && tap.double_tap && !dragged && abs(delta)<10 && abs(vertical)<10)
                action(8);
            else
                settle_slide();
            if (GetCapture()==w) ReleaseCapture();
            frame(w);
            return 0;
        }
        if (down)
            ReleaseCapture();
        down = 0;
        return 0;
    case WM_CAPTURECHANGED:
    case WM_CANCELMODE:
        prize_press=0;
        box_drag.held=false;
        if (page==PAIR || page==FUSION) pairing.drag=-1;
        if (down && stage_page(page)) settle_slide();
        if (down && sheet_visible() && !sheet_left) settle_sheet(page);
        down = 0;
        return 0;
    case WM_CHAR:
        if (page == RENAME) {
            int n = (int)wcslen(editing);
            if (wp == 13)
                action(11);
            else if (wp == 8 && n)
                editing[n - 1] = 0;
            else if (wp >= 32 && wp <= 65535 && n < 16) {
                editing[n] = (WCHAR)wp;
                editing[n + 1] = 0;
            }
        }
        return 0;
    case WM_KEYDOWN:
        if (box_busy()) return 0;
        if (panel.active || memory_index>=0) return 0;
        if (sale_uid || upgrade_open) {
            if (wp==VK_ESCAPE) { action(26); frame(w); }
            return 0;
        }
        if (page==BOOK && section==LOGBOOK && !down && (wp==VK_UP || wp==VK_DOWN)) {
            scroll_log(log_offset+(wp==VK_UP?-LOG_ROW:LOG_ROW));
            frame(w);
            return 0;
        }
        if (page==BOOK && (wp==VK_LEFT || wp==VK_RIGHT) && !down) {
            turn_leaf(wp==VK_LEFT?-1:1);
            frame(w);
            return 0;
        }
        if (!preview.active && !sheet_left && stage_page(page) && (wp == VK_LEFT || wp == VK_RIGHT) && !down && !(lp & (1L << 30))) {
            flip(wp == VK_LEFT ? -1 : 1);
            frame(w);
            return 0;
        }
        if (wp == VK_ESCAPE && !preview.active) {
            if (page == TANK)
                DestroyWindow(w);
            else
                action(1);
        }
        if (wp == VK_F8 && !(lp & (1L << 30))) {
            advance_test_time(DAY);
            frame(w);
            UpdateWindow(w);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        HDC prior=screen;
        int slot=panel.previous && panel.previous==surfaces[0].dc ? 1 : 0;
        HDC live=surface_dc(slot,dc);
        if (!live) {
            EndPaint(w,&ps);
            return 0;
        }
        screen=live;
        int state=SaveDC(screen);
        draw();
        if (state) RestoreDC(screen,state);
        screen=prior;
        HDC output=live;
        uint64_t elapsed=GetTickCount64()-panel.start;
        if (panel.active && elapsed>=PANEL_MS) panel.active=false;
        if (panel.active) {
            HDC composite=surface_dc(2,dc);
            if (composite) {
                panel_frame(composite,live,panel.previous,(int)elapsed);
                output=composite;
            } else panel.active=false;
        }
        if (left || top) {
            SaveDC(dc);
            ExcludeClipRect(dc, left, top, left + width, top + height);
            FillRect(dc, &ps.rcPaint, GetStockObject(BLACK_BRUSH));
            RestoreDC(dc, -1);
        }
        if (width==960 && height==640)
            BitBlt(dc,left,top,960,640,output,0,0,SRCCOPY);
        else
            StretchBlt(dc,left,top,width,height,output,0,0,960,640,SRCCOPY);
        if (!panel.active) {
            panel.previous=(page==GALLERY || subpage(page))?live:NULL;
            panel.source=page;
        }
        EndPaint(w, &ps);
        return 0;
    }
    case WM_DESTROY:
        for (int i=0;i<3;i++) release_surface(&surfaces[i]);
        panel.previous=NULL;
        save();
        DeleteObject(normal);
        DeleteObject(title);
        DeleteObject(small);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
int WINAPI WinMain(HINSTANCE app, HINSTANCE prev, LPSTR args, int visible) {
    (void)prev;
    SetProcessDPIAware();
#ifdef CYBERFISH_TEST
    (void)args;
    testing = true;
#else
    char *arg = strtok(args, " \t\"");
    while (arg) {
        if (!_stricmp(arg, "--test"))
            testing = true;
        arg = strtok(NULL, " \t\"");
    }
#endif
    HANDLE lock =
        CreateMutexW(NULL, FALSE, testing ? L"Local\\CyberFishTest" : L"Local\\CyberFishPlay");
    if (!lock || GetLastError() == ERROR_ALREADY_EXISTS)
        return 1;
    WCHAR dir[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
    if (!len || len >= MAX_PATH - 40)
        return 2;
    if (testing) {
        wcscat(dir, L"\\CyberFishTest");
        CreateDirectoryW(dir, NULL);
    }
    if (!paths(dir))
        return 3;
    srand((unsigned)time(NULL));
    if (!read_save(primary, &g) && !read_save(backup, &g)) {
        if (GetFileAttributesW(primary) != INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesW(backup) != INVALID_FILE_ATTRIBUTES) {
            MessageBoxW(NULL, L"存档和备份均无法读取。已保留原文件。", L"CyberFish", MB_ICONERROR);
            return 4;
        }
        game_new(&g, time(NULL));
    }
    if (testing) {
        int64_t ahead = g.stamp - (int64_t)time(NULL);
        offset = ahead > 0 ? ahead : 0;
    }
    WNDCLASSW wc = {.style = CS_DBLCLKS,
                    .lpfnWndProc = events,
                    .hInstance = app,
                    .lpszClassName = L"CyberFish",
                    .hCursor = LoadCursor(NULL, IDC_ARROW)};
    if (!RegisterClassW(&wc))
        return 5;
    RECT bounds = {0, 0, 960, 640};
    AdjustWindowRect(&bounds, WS_OVERLAPPEDWINDOW, FALSE);
    HWND w = CreateWindowW(
        wc.lpszClassName, testing ? L"CyberFish  /  测试模式  F8 +1天" : L"CyberFish  /  赛博鱼缸",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left,
        bounds.bottom - bounds.top, NULL, NULL, app, NULL);
    if (!w)
        return 6;
    ShowWindow(w, visible);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CloseHandle(lock);
    return 0;
}
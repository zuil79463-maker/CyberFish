#pragma once
// Short-lived effects are keyed by pet ID, independent of tank slot order.
enum { PURCHASE_MS=1450, UPGRADE_MS=1850 };
static struct {
    uint64_t start;
    int view, item, quantity;
    bool unlock, waiting;
} receipt;
static struct {
    uint64_t start;
    uint32_t uid;
    int level,reward;
} upgrades[TANK_CAPACITY];

static bool purchase_visible(void) {
    return receipt.view!=0 && receipt.view==page && !receipt.waiting && now-receipt.start<PURCHASE_MS;
}
static void purchased(int quantity,bool unlock) {
    if (receipt.view==page && receipt.item==*stage_index() && now-receipt.start<650) {
        quantity+=receipt.quantity;
        if (receipt.waiting) unlock=receipt.unlock;
    }
    receipt.view=page;
    receipt.item=page==SHOP ? product : bait;
    receipt.waiting=slide!=0;
    receipt.start=now;
    receipt.quantity=quantity;
    receipt.unlock=unlock;
    until=0;
}
static void record_level(int i,int reward) {
    Pet *p=&g.pet[i];
    int slot=0;
    for (int j=0;j<TANK_CAPACITY;j++) {
        if (upgrades[j].uid==p->uid || !upgrades[j].uid) { slot=j; break; }
        if (upgrades[j].start<upgrades[slot].start) slot=j;
    }
    upgrades[slot].uid=p->uid;
    upgrades[slot].level=level(p);
    upgrades[slot].start=now;
    upgrades[slot].reward=reward;
}
static void record_upgrades(void) {
    for (int i=0;i<g.tank.count;i++)
        if (food.leveled[i]) record_level(i,LEVEL_REWARD);
}
static bool effects_active(void) {
    if (purchase_visible()) return true;
    for (int i=0;i<TANK_CAPACITY;i++)
        if (upgrades[i].uid && now-upgrades[i].start<UPGRADE_MS) return true;
    return false;
}

static void sparkle(int x,int y,int r,COLORREF color) {
    POINT points[]={{x,y-r},{x+2,y-2},{x+r,y},{x+2,y+2},
                    {x,y+r},{x-2,y+2},{x-r,y},{x-2,y-2}};
    HGDIOBJ pen=SelectObject(screen,GetStockObject(NULL_PEN));
    HGDIOBJ brush=SelectObject(screen,GetStockObject(DC_BRUSH));
    SetDCBrushColor(screen,color);
    Polygon(screen,points,8);
    SelectObject(screen,brush);
    SelectObject(screen,pen);
}
static void halo(int x,int y,int w,int h,COLORREF color) {
    HPEN pen=CreatePen(PS_SOLID,2,color);
    HGDIOBJ old=SelectObject(screen,pen);
    HGDIOBJ fill=SelectObject(screen,GetStockObject(NULL_BRUSH));
    Ellipse(screen,x-w,y-h,x+w,y+h);
    SelectObject(screen,fill);
    SelectObject(screen,old);
    DeleteObject(pen);
}

// Composite a moving badge, a travelling ring, and staggered four-point stars.
static void celebration(int x,int y,int badge_x,int badge_y,int width,
                        const WCHAR *text,float t,COLORREF accent,bool stage) {
    if (t>=1.f) return;
    float opacity=min(1.f,min(t*12.f,(1.f-t)*4.f));
    if (opacity<=0.f) return;
    HDC dst=screen;
    HDC layer=CreateCompatibleDC(dst);
    if (!layer) return;
    HBITMAP bmp=CreateCompatibleBitmap(dst,960,640);
    if (!bmp) { DeleteDC(layer); return; }
    HGDIOBJ old=SelectObject(layer,bmp);
    BitBlt(layer,0,0,960,640,dst,0,0,SRCCOPY);
    screen=layer;
    SetBkMode(screen,TRANSPARENT);
    float spread=1.f-(1.f-t)*(1.f-t)*(1.f-t);
    if (t<.55f) {
        int r=stage ? 188+(int)(113*spread) : 36+(int)(118*spread);
        float a=1.f-t/.75f;
        COLORREF c=RGB((int)(GetRValue(accent)*a),(int)(GetGValue(accent)*a),(int)(GetBValue(accent)*a));
        halo(x,stage ? 347 : y,r,stage ? r/7 : r/2,c);
    }
    for (int j=0;j<22;j++) {
        float u=(t-(j%5)*.037f)*1.35f;
        if (u<=0.f || u>=1.f) continue;
        float angle=j*2.39996f;
        float radius=(stage ? 170.f : 40.f)+(1.f-(1.f-u)*(1.f-u))*(52+17*(j%5));
        int sx=x+(int)(radius*cosf(angle));
        int sy=y+(int)(radius*.47f*sinf(angle)-u*(stage ? 35 : 55));
        int size=(int)((4+j%7)*sinf(3.14159f*u));
        if (size<1 || (stage && sy<80)) continue;
        if (size>=4) sparkle(sx,sy,size,j%3 ? accent : white);
        else rect(sx-size,sy-size,2*size,2*size,accent,2*size);
    }
    int bx=badge_x-width/2, by=badge_y+(int)(16*(1.f-spread)-t*(stage?4:25));
    rect(bx,by,width,42,accent,40);
    rect(bx+2,by+2,width-4,38,stage ? RGB(9,41,49) : RGB(45,32,13),38);
    label(bx,by,width,42,small,accent,true,L"%ls",text);
    screen=dst;
    BLENDFUNCTION blend={AC_SRC_OVER,0,(BYTE)lroundf(255.f*opacity),0};
    AlphaBlend(dst,0,0,960,640,layer,0,0,960,640,blend);
    SelectObject(layer,old);
    DeleteObject(bmp);
    DeleteDC(layer);
}
// On first purchase a ribbon of light uncovers the original mesh colours.
static void reveal_fish(DWORD pixels[][960],DWORD background[][960],int height) {
    if (!purchase_visible() || !receipt.unlock || slide || now-receipt.start>=560) return;
    int edge=140+(int)(now-receipt.start)*680/560;
    for (int y=0;y<height;y++) {
        for (int x=170;x<790;x++) {
            int d=x+(y-142)/4-edge;
            if (d < -54) continue;
            DWORD color=pixels[y][x];
            if (color==background[y][x]) continue;
            if (d>=16) pixels[y][x]=0x020610;
            else {
                unsigned v=(unsigned)(d<0 ? (54+d)*256/54 : (16-d)*256/16);
                if (d>=0) color=0x020610;
                DWORD rb=((color&0xff00ff)*(256-v)+0xaf00f1UL*v);
                DWORD green=((color&0xff00)*(256-v)+0xff00*v);
                pixels[y][x]=((rb>>8)&0xff00ff)|((green>>8)&0xff00);
            }
        }
    }
}
static void draw_effects(void) {
    WCHAR text[96];
    if (purchase_visible()) {
        if (page==SHOP)
            swprintf(text,96,receipt.unlock ? L"%ls已解锁   ·   新增 %d 只" : L"%ls   ·   新增 %d 只",
                     species[receipt.item],receipt.quantity);
        else
            swprintf(text,96,L"%ls鱼饵  +%d 份   ·   使用中",diet[receipt.item],receipt.quantity);
        celebration(480,214,480,376,326,text,(float)(now-receipt.start)/PURCHASE_MS,mint,true);
    }
    // Resolve close neighbours before drawing their moving level labels.
    POINT badges[TANK_CAPACITY];
    int used=0;
    for (int k=0;k<TANK_CAPACITY;k++) {
        if (!upgrades[k].uid || now-upgrades[k].start>=UPGRADE_MS) continue;
        int i=0;
        while (i<g.tank.count && g.pet[i].uid!=upgrades[k].uid) i++;
        if (i==g.tank.count) continue;
        FishInstance *f=&g.tank.fish[i];
        int x=2*(f->x-g.tank.camera.x)/UNIT, y=2*(f->y-g.tank.camera.y)/UNIT;
        bool visible=page==TANK && x>=0 && x<960 && y>=0 && y<640;
        int bx=visible ? max(167,min(793,x)) : 480;
        int by=visible ? (y<175 ? y+85 : y-110) : 130;
        int step=by<320 ? 60 : -60;
        for (int attempt=0;attempt<10;attempt++) {
            bool overlap=false;
            for (int j=0;j<used;j++)
                if (abs(badges[j].x-bx)<328 && abs(badges[j].y-by)<58) overlap=true;
            if (!overlap) break;
            by+=step;
            if (by<40) by=570;
            if (by>580) by=50;
        }
        badges[used++]=(POINT){bx,by};
        if (!visible) { x=bx; y=by+20; }
        swprintf(text,96,upgrades[k].reward ? L"%.6ls  升至 Lv.%d    +%d 金币" : L"%.6ls  升至 Lv.%d",
                 name(g.pet+i),upgrades[k].level,upgrades[k].reward);
        celebration(x,y,bx,by,320,text,(float)(now-upgrades[k].start)/UPGRADE_MS,RGB(255,209,103),false);
    }
}

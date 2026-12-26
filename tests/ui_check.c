#include "../tools/cyber.c"
#include <assert.h>
static void capture(const char *path, void *pixels) {
    GdiFlush();
    FILE *f = fopen(path, "wb");
    assert(f);
    assert(fwrite(pixels, 4, 960 * 640, f) == 960 * 640);
    fclose(f);
}
static void drag_card(HWND w,int x,int y,int end_x,int end_y) {
    SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(x,y));
    SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(end_x,end_y));
    SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(end_x,end_y));
}
static void check_sliding(HWND w,void *pixels) {
    for (int i=0;i<3;i++) {
        show(((int[]){GALLERY,SHOP,BAIT})[i]);
        *stage_index()=0;
        drag_card(w,480,240,444,241);
        assert(*stage_index()==0 && slide<=0);
        advance_slide(400);
        assert(!slide && !slide_left);
        SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(700,210));
        SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(400,210));
        frame(w);
        assert(slide==-300 && *stage_index()==0);
        draw();
        capture((const char*[]){"build-host/swipe-fish.bgra","build-host/swipe-shop.bgra","build-host/swipe-bait.bgra"}[i],pixels);
        SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(400,210));
        assert(*stage_index()==1 && slide_start==300);
        while (slide_left) {
            int last_shift=slide;
            advance_slide(16);
            assert(slide>=0 && slide<=last_shift);
        }
        assert(!slide);
        drag_card(w,260,210,530,210);
        assert(*stage_index()==0 && slide_start==-330);
        advance_slide(400);
    }
    puts("PASS: two-model swipe continuity, settling and short-swipe rebound");
}
static void check_pairing(HWND w,void *pixels) {
    Game original=g;
    g.coins=1000;
    for(int i=0;i<7;i++) assert(!buy(&g,i));
    show(PAIR);
    draw();
    capture("build-host/pair-empty.bgra",pixels);
    SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),0);
    assert(pairing.scroll==ROW_H);
    drag_card(w,180,440,180,560);
    assert(!pairing.scroll && pairing.slot[0]<0);
    drag_card(w,180,440,210,175);
    assert(pairing.slot[0]==0);
    drag_card(w,180,440,210,285);
    assert(pairing.slot[1]==0 && pairing.slot[0]==0 && !g.hatch && !until);
    drag_card(w,450,440,210,285);
    assert(pairing.slot[1]==1 && pairing.slot[0]==0 && !g.hatch && !until);
    click(210,175);
    assert(pairing.slot[0]<0);
    drag_card(w,180,560,210,285);
    drag_card(w,180,440,210,175);
    assert(!g.hatch && pairing.slot[0]==0 && pairing.slot[1]==3 && g.coins==300);
    assert(!g.pet[0].cooldown && !g.pet[3].cooldown && breeding_error(&g,0,3));
    draw();
    capture("build-host/pair-blocked.bgra",pixels);
    g.pet[0].age=g.pet[3].age=14*DAY;
    g.pet[0].xp=g.pet[3].xp=2560;
    g.pet[0].full=g.pet[3].full=0;
    draw();
    assert(!breeding_error(&g,0,3) && !g.hatch && g.coins==300);
    drag_card(w,180,440,210,175);
    assert(g.hatch && g.coins==250 && g.parents[0]==g.pet[0].uid && g.parents[1]==g.pet[3].uid);
    draw();
    capture("build-host/pair-active.bgra",pixels);
    action(1);
    show(PAIR);
    drag_card(w,180,440,210,175);
    assert(g.coins==250 && pairing.slot[0]<0);
    assert(advance(&g,g.hatch) && !g.hatch && g.tank.count==11);
    draw();
    assert(pairing.slot[1]<0);
    g=original;
    save();
    show(TANK);
    puts("PASS: breeding cards, wheel and drag scrolling, rejection, fee, hatch and return");
}
int main(void) {
    assert(paths(L"build-host"));
    game_new(&g, 1800000000);
    HDC desktop = GetDC(NULL);
    screen = CreateCompatibleDC(desktop);
    void *pixels;
    BITMAPINFO bi = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                   .biWidth = 960,
                                   .biHeight = -640,
                                   .biPlanes = 1,
                                   .biBitCount = 32}};
    HBITMAP bmp = CreateDIBSection(desktop, &bi, DIB_RGB_COLORS, &pixels, NULL, 0);
    assert(bmp && screen);
    HGDIOBJ old = SelectObject(screen, bmp);
    normal = font(23, 500);
    title = font(33, 700);
    small = font(19, 400);
    show(TANK);
    swim(&g, &food, 50, (MotionInput){0});
    render_aquarium(&g.tank, band);
    draw();
    capture("build-host/tank.bgra", pixels);
    Aquarium original = g.tank;
    g.tank.fish[2].x = g.tank.camera.x + 120 * UNIT;
    g.tank.fish[2].y = g.tank.camera.y + 200 * UNIT;
    g.tank.fish[2].z = 64000;
    COLORREF tank_color = GetPixel(screen,5,315);
    click(240,400);
    assert(page == GALLERY && selected == 2 && preview.active);
    update_preview(0);
    int initial_scale = preview.scale;
    assert(preview.x==240 && preview.y==400);
    draw();
    assert(GetPixel(screen,5,315)==tank_color);
    now=preview.start+PREVIEW_MS/2;
    update_preview(16);
    assert(preview.x==360 && preview.y==305 && preview.scale>initial_scale);
    draw();
    COLORREF half=GetPixel(screen,5,315);
    capture("build-host/preview-mid.bgra",pixels);
    now=preview.start+PREVIEW_MS;
    update_preview(16);
    assert(!preview.active);
    render_fish(stage_species(),0,500,256,gallery_band);
    draw();
    COLORREF full=GetPixel(screen,5,315);
    assert(tank_color!=full && half!=full && half!=tank_color);
    assert(abs(2*GetBValue(half)-GetBValue(full)-GetBValue(tank_color))<=2);
    action(15);
    assert(page == PROFILE && selected == 2);
    action(1);
    update_sheet(SHEET_MS);
    assert(page == GALLERY && selected == 2);
    flip(-1);
    assert(selected==1);
    g.tank.fish[1].x=650*UNIT;
    g.tank.fish[1].y=350*UNIT;
    action(1);
    assert(page == TANK && preview.active);
    now=preview.start+PREVIEW_MS/2;
    update_preview(16);
    assert(preview.x==480 && preview.y==265);
    assert(g.tank.camera.x==410*UNIT && g.tank.camera.y==190*UNIT);
    draw();
    capture("build-host/preview-return.bgra",pixels);
    g.tank.fish[1].x=900*UNIT;
    g.tank.fish[1].y=90*UNIT;
    now=preview.start+PREVIEW_MS;
    update_preview(16);
    assert(!preview.active && g.tank.camera.x==480*UNIT && !g.tank.camera.y);
    selected=0;
    g.tank=original;
    puts("PASS: tank zoom, gallery switch, reverse zoom, camera tracking and edge clamp");
    Camera c = g.tank.camera;
    g.tank.camera = (Camera){.x = 0, .y = 320 * UNIT};
    draw();
    click(470, 310);
    assert(page == TANK && g.tank.camera.y != 320 * UNIT);
    g.tank.camera = c;
    show(TANK);
    draw();
    assert(count == 0);
    selected = 2;
    show(GALLERY);
    for (int i=0; i<2; ++i) {
        draw();
        assert(count==3 && buttons[i].id==4+i);
        click(875,50+70*i);
        assert(page==(i ? PAIR : SHOP));
        action(1);
        assert(page==GALLERY && selected==2);
    }
    selected = 0;
    g.pet[0].xp=15;
    render_fish(0,0,500,256,gallery_band);
    draw();
    capture("build-host/gallery.bgra", pixels);
    assert(count == 3);
    action(15);
    assert(page == PROFILE);
    update_sheet(SHEET_MS/2);
    assert(sheet_height == 320);
    draw();
    assert(count == 0);
    // The upper half of the gallery stays intact while details slide over it.
    GdiFlush();
    FILE *gallery = fopen("build-host/gallery.bgra", "rb");
    assert(gallery);
    DWORD row[960];
    for (int y=0;y<320;y++) {
        assert(fread(row,sizeof row,1,gallery)==1);
        assert(!memcmp(row,(DWORD *)pixels+y*960,sizeof row));
    }
    fclose(gallery);
    capture("build-host/profile-mid.bgra", pixels);
    update_sheet(SHEET_MS);
    draw();
    assert(count == 2 && buttons[0].id == 9 && buttons[1].id == 10);
    capture("build-host/profile.bgra", pixels);
    g.pet[0].xp = 0;
    action(1);
    draw();
    assert(page==GALLERY);
    update_sheet(SHEET_MS);
    draw();
    click(875, 50);
    assert(page == SHOP && product == 0);
    for (int i = 0; i < SPECIES; i++)
        assert(species_unlocked(&g, i) == (i < STARTERS));
    render_fish(stage_species(), 0, 500, 256, gallery_band);
    draw();
    assert(GetPixel(screen,480,210)!=RGB(2,6,16));
    capture("build-host/store.bgra", pixels);
    product = 4;
    render_fish(stage_species(), 0, 500, 256, gallery_band);
    draw();
    capture("build-host/store-shadow.bgra", pixels);
    assert(GetPixel(screen,480,210)==RGB(2,6,16));
    assert(count==4);
    click(760, 500);
    assert(g.coins == 0 && g.tank.count == 4 && species_unlocked(&g,4));
    until=0;
    draw();
    assert(GetPixel(screen,480,210)!=RGB(2,6,16));
    capture("build-host/store-color.bgra", pixels);
    flip(1);
    action(16);
    assert(!species_unlocked(&g,5) && g.tank.count==4);
    product=0;
    action(1);
    draw();
    click(875, 120);
    assert(page == PAIR);
    draw();
    Game saved;
    assert(read_save(primary, &saved) && saved.tank.count == 4);
    assert(species_unlocked(&saved,4) && !transfer(&saved,3) && species_unlocked(&saved,4));
    saved.pet[3].parents[0]=1;
    saved.pet[3].parents[1]=2;
    assert(species_unlocked(&saved,4));
    assert(!transfer(&saved,0) && species_unlocked(&saved,0));
    puts("PASS: shop starter colors, silhouette, purchase, insufficient funds, storage, offspring and reload");
    action(1);
    draw();
    click(875,190);
    assert(page==BAIT);
    draw();
    click(750,480);
    assert(!g.stock[0] && !g.coins);
    g.coins=100;
    until=0;
    for (int k=0;k<3;k++) {
        assert(bait==k);
        slide=0;
        gallery_time=600;
        draw();
        capture((const char*[]){"build-host/blue.bgra","build-host/purple.bgra","build-host/red.bgra"}[k],pixels);
        click(750,480);
        assert(meal==k && g.stock[k]==10);
        draw();
        click(890,215);
    }
    assert(g.coins==69 && bait==0);
    draw();
    click(300,570);
    assert(!meal && g.coins==69);
    click(750,570);
    assert(g.coins==59 && g.stock[0]==110);
    assert(read_save(primary,&saved) && saved.stock[0]==110 && saved.stock[1]==10 && saved.stock[2]==10);
    click(850,50);
    assert(page==GALLERY && selected==0);
    Food portions={0};
    assert(feed(&saved,&portions,480,260,1) && saved.stock[1]==9);
    assert(!feed(&saved,&portions,480,260,1) && saved.stock[1]==9);
    puts("PASS: 1 and 10 bait boxes, stock persistence, one portion per successful feed");
    // Exercise the real window message handler using the isolated test save.
    WNDCLASSW wc = {.lpfnWndProc = events, .hInstance = GetModuleHandleW(NULL),
                    .lpszClassName = L"CyberFishKeyCheck"};
    assert(RegisterClassW(&wc));
    DeleteObject(normal);
    DeleteObject(title);
    DeleteObject(small);
    game_new(&g, time(NULL));
    HWND w = CreateWindowW(wc.lpszClassName, L"F8 check", WS_POPUP, 0, 0, 960, 640,
                           NULL, NULL, wc.hInstance, NULL);
    assert(w);
    check_sliding(w,pixels);
    check_pairing(w,pixels);
    g.stock[0]=1;
    SendMessageW(w,WM_LBUTTONDBLCLK,0,MAKELPARAM(320,240));
    assert(page==TANK && food.cooldown>0);
    food=(Food){0};
    puts("PASS: gallery shortcuts and double-click feeding");
    SendMessageW(w, WM_KEYDOWN, VK_F8, 0);
    assert(g.pet[0].age < DAY && !offset);
    show(SHOP);
    draw();
    SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(610,220));
    SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(320,220));
    assert(product==1 && page==SHOP && selected==0 && g.coins==100);
    SendMessageW(w,WM_KEYDOWN,VK_LEFT,0);
    assert(product==0);
    flip(-1);
    assert(product==SPECIES-1);
    flip(1);
    show(GALLERY);
    draw();
    SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(640,210));
    SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(370,220));
    SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(370,220));
    assert(selected==1 && page==GALLERY);
    SendMessageW(w,WM_KEYDOWN,VK_LEFT,0);
    assert(selected==0);
    draw();
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(140,165));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(140,165));
    assert(page == MODEL && selected == 0);
    draw();
    assert(count == 0);
    assert(transitioning);
    int remaining = ZOOM_MS - zoom_ms;
    float previous = zoom_fraction();
    for (int i=0; i<remaining; i+=16) {
        update_zoom(min(16,remaining-i));
        assert(zoom_fraction() >= previous);
        previous = zoom_fraction();
        draw();
    }
    assert(!transitioning && zoom_fraction()==1.f);
    capture("build-host/showcase.bgra", pixels);
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(405,275));
    demo.pressed = now - HOLD_MS;
    model_frame(100);
    assert(demo.active && demo.amount>0 && demo.amount<1);
    for (int k=0;k<6;k++) model_frame(100);
    draw();
    assert(demo.amount==1 && GetPixel(screen,480,570)==RGB(0,0,0));
    capture("build-host/swim.bgra",pixels);
    float start_x=demo.x;
    for(int k=0;k<20;k++) model_frame(100);
    assert(demo.x-start_x>300);
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(405,275));
    assert(demo.active && !down && page==MODEL);
    for(int k=27;k<84;k++) model_frame(100);
    assert(demo.amount==1);
    for(int k=0;k<RETURN_MS;k+=20) {
        float previous_amount = demo.amount;
        uint32_t before = stage_offset;
        model_frame(20);
        assert(demo.amount < previous_amount && stage_offset-before <= 17);
        if (!k) assert(demo.x < -5.f);
    }
    assert(demo.amount==0 && page==MODEL);
    draw();
    assert(GetPixel(screen,480,570)!=RGB(0,0,0));
    int old_species = g.pet[selected].species;
    for (int k=0; k<SPECIES; ++k) {
        g.pet[selected].species = k;
        angle = 143000;
        show(MODEL);
        down = 1;
        dragged = false;
        demo.pressed = now-HOLD_MS;
        if (k==0) {
            // Release just before the timer would recognize the long press.
            SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(405,275));
            assert(demo.active && !down);
        }
        for (int j=0; j<84; ++j) {
            model_frame(100);
            if (j==0 && k>0 && k<12)
                SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(405,275));
            assert(demo.active && demo.elapsed==(j+1)*100);
            if (j<5 || j%3) continue;
            draw();
            GdiFlush();
            DWORD *pixel=pixels;
            for (int y=0;y<640;y++){
                assert(pixel[y*960]==0 && pixel[y*960+959]==0);
            }
            for (int x=0;x<960;x++){
                assert(pixel[x]==0 && pixel[639*960+x]==0);
            }
        }
        // Cross the lap boundary between frames, then settle at the initial yaw.
        demo.elapsed = SWIM_MS - 31;
        model_frame(16);
        int before_turn = angle;
        model_frame(32);
        assert(abs(shortest_turn(angle-before_turn)) < 1600);
        for (int j=17; j<RETURN_MS; j+=100) model_frame(min(100,RETURN_MS-j));
        assert(page==MODEL && !demo.active && !demo.fade && angle==143000);
        if (down) {
            model_frame(100);
            assert(!demo.active);
            SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(405,275));
            assert(page==MODEL && !down);
        }
    }
    g.pet[selected].species = old_species;
    show(MODEL);
    puts("PASS: 13 one-shot paths, early release, threshold release and no repeat on hold");
    puts("PASS: hold, black fade, swimming, release and stage restore");
    int initial = angle;
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(360,260));
    SendMessageW(w, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(600,260));
    demo.pressed = now - HOLD_MS;
    model_frame(100);
    assert(!demo.active);
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(600,260));
    assert(page == MODEL && angle != initial);
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(83,85));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(83,85));
    assert(page == GALLERY && selected == 0 && transitioning);
    update_zoom(zoom_ms/2);
    draw();
    assert(zoom_fraction()>0.f && zoom_fraction()<1.f);
    capture("build-host/zoom-mid.bgra",pixels);
    float mid = zoom_fraction();
    action(8);
    assert(zoom_fraction()==mid);
    update_zoom(ZOOM_MS);
    action(1);
    update_zoom(ZOOM_MS);
    assert(!transitioning && !zoom_ms && page==GALLERY);
    puts("PASS: gallery zoom transitions, reversal and return");
    draw();
    assert(count == 3);
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(60,210));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(260,220));
    assert(selected==2);
    action(8);
    update_zoom(ZOOM_MS);
    SendMessageW(w, WM_KEYDOWN, VK_ESCAPE, 0);
    assert(page == GALLERY && selected == 2);
    update_zoom(ZOOM_MS);
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(720,590));
    SendMessageW(w, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(710,400));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(710,400));
    assert(page==PROFILE && selected==2);
    update_sheet(SHEET_MS);
    draw();
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(200,535));
    SendMessageW(w, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(200,575));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(200,575));
    update_sheet(SHEET_MS);
    assert(page==PROFILE && sheet_height==640 && g.tank.count==3);
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(300,120));
    SendMessageW(w, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(300,320));
    assert(sheet_height==440);
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(300,320));
    update_sheet(SHEET_MS);
    assert(page==GALLERY && selected==2 && !sheet_height);
    puts("PASS: profile slide, short drag over storage, pull down and selection");
    action(15);
    update_sheet(SHEET_MS);
    draw();
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(200,535));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(200,535));
    assert(page==GALLERY && g.tank.count==2 && selected==1);
    action(15);
    update_sheet(SHEET_MS);
    draw();
    assert(count==3 && buttons[0].id==9 && buttons[1].id==12 && buttons[2].id==10);
    for (int i=0; i<3; i++) {
        RECT r=buttons[i].r;
        assert(r.top==515 && r.right-r.left==268);
        if (i) assert(r.left-buttons[i-1].r.right==16);
    }
    capture("build-host/profile-stored.bgra", pixels);
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(720,535));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(720,535));
    assert(page==RENAME);
    action(1);
    draw();
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(460,535));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(460,535));
    assert(page==BOXPAGE && swapping);
    draw();
    click(825,110);
    assert(page==BOXPAGE && !swapping);
    action(1);
    assert(page==PROFILE && selected==1);
    puts("PASS: profile action row, no back button, exchange opens storage");
    action(9);
    assert(g.tank.count==1 && selected==0);
    flip(1);
    assert(selected==0);
    draw();
    assert(count==3);
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(430,120));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(440,180));
    assert(page==GALLERY);
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(430,120));
    SendMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(440,360));
    assert(page==TANK);
    puts("PASS: gallery shortcuts, four swipe directions and short swipe rejection");
    game_new(&g,time(NULL));
    testing = true;
    show(MODEL);
    SendMessageW(w, WM_KEYDOWN, VK_F8, 0);
    assert(g.pet[0].age / DAY == 1 && g.coins == 120 && g.pet[0].full == 8);
    assert(read_save(primary, &saved) && saved.pet[0].age / DAY == 1);
    SendMessageW(w, WM_KEYDOWN, VK_F8, 1L << 30);
    assert(g.pet[0].age / DAY == 1);
    show(TANK);
    draw();
    SendMessageW(w, WM_LBUTTONDOWN, 0, MAKELPARAM(460, 30));
    assert(g.pet[0].age / DAY == 2 && g.coins == 140);
    show(PROFILE);
    SendMessageW(w, WM_KEYDOWN, VK_F8, 0);
    assert(read_save(primary, &saved) && saved.pet[0].age / DAY == 3);
    DestroyWindow(w);
    puts("PASS: F8 normal isolation, model/profile, repeat suppression, button and saved ages");
    SelectObject(screen, old);
    DeleteObject(bmp);
    DeleteDC(screen);
    ReleaseDC(NULL, desktop);
    puts("PASS: Win32 menu, profile, model, purchase, breeding page and persistence");
    return 0;
}

// Hidden-window stress test for GDI lifetime and repeated gallery transitions.
#include "../tools/cyber.c"
#include <assert.h>

static void paint_once(HWND window) {
    InvalidateRect(window,NULL,FALSE);
    SendMessageW(window,WM_PAINT,0,0);
    GdiFlush();
}
static void round_trip(HWND w,int destination) {
    int pages[]={destination,GALLERY};
    for (int i=0;i<2;i++) {
        show(pages[i]);
        assert(panel.active);
        frame(w);
        for (int step=0;step<=4;step++) {
            panel.start=GetTickCount64()-step*PANEL_MS/4;
            paint_once(w);
        }
        assert(!panel.active && panel.previous && panel.source==page);
    }
}
int main(int argc,char **argv) {
    int seconds=argc>1?atoi(argv[1]):0;
    if (seconds<0 || seconds>7200) return 2;
    assert(paths(L"build-host"));
    game_new(&g,time(NULL));
    WNDCLASSW wc={.lpfnWndProc=events,.hInstance=GetModuleHandleW(NULL),
                  .lpszClassName=L"CyberFishPaintTest"};
    assert(RegisterClassW(&wc));
    HANDLE process=GetCurrentProcess();
    DWORD baseline=GetGuiResources(process,GR_GDIOBJECTS);
    for (int cycle=0;cycle<2;cycle++) {
        // Restore an actual paid draw in a fresh window, including its modal state.
        game_new(&g,time(NULL));
        assert(!buy_blind_box(&g));
        uint32_t uid=g.box_prize.uid;
        assert(write_save(&g));
        memset(&g,0,sizeof g);
        assert(read_save(primary,&g));
        HWND w=CreateWindowW(wc.lpszClassName,L"Paint check",WS_POPUP,0,0,960,640,
                             NULL,NULL,wc.hInstance,NULL);
        assert(w);
        KillTimer(w,1);
        paint_once(w);
        assert(page==SHOP && product==BOX_SLOT && g.box_prize.uid==uid);
        assert(button_at(650,515)==KEEP_PRIZE && button_at(320,515)==SELL_PRIZE);
        frame(w); paint_once(w); // Warm both alternating display surfaces.
        DWORD modal_handles=GetGuiResources(process,GR_GDIOBJECTS);
        ULONGLONG dialog_start=GetTickCount64();
        for (int i=0;i<120;i++) { frame(w); paint_once(w); }
        printf("Prize dialog: 120 frames in %d ms\n",(int)(GetTickCount64()-dialog_start));
        assert(GetGuiResources(process,GR_GDIOBJECTS)==modal_handles);
        SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(650,515));
        SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(650,515));
        assert(!g.box_prize.uid && g.pet[STARTERS].uid==uid && g.coins==50);
        box_closes=GetTickCount64();
        now=box_closes;
        until=0;
        paint_once(w);
        // The Keep button overlaps the next purchase after the lid closes.
        SendMessageW(w,WM_LBUTTONDBLCLK,0,MAKELPARAM(650,515));
        SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(650,515));
        assert(!g.box_prize.uid && g.coins==50);
        SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(650,515));
        SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(650,515));
        assert(g.box_prize.uid && g.coins==0);
        box_started=GetTickCount64()-PRIZE_READY;
        frame(w);
        paint_once(w);
        SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(320,515));
        SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(480,350));
        SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(320,515));
        assert(g.box_prize.uid && !g.coins);
        action(SELL_PRIZE);
        assert(!g.box_prize.uid && g.coins==50);
        product=0;
        show(TANK);
        show(GALLERY);
        frame(w);
        paint_once(w);
        const int pages[]={SHOP,PAIR,FUSION,BAIT,BOOK,ARCADE};
        const int n=(int)(sizeof pages/sizeof pages[0]);
        for (int i=0;i<n;i++) round_trip(w,pages[i]);
        DWORD warm=GetGuiResources(process,GR_GDIOBJECTS);
        ULONGLONG begin=GetTickCount64();
        int runs=0;
        do {
            round_trip(w,pages[runs%n]);
            runs++;
            assert(GetGuiResources(process,GR_GDIOBJECTS)==warm);
            if (cycle && seconds) Sleep(150);
        } while (cycle && seconds ? GetTickCount64()-begin<seconds*1000ULL : runs<45);
        int duration=(int)(GetTickCount64()-begin);
        // Resize across both aspect ratios, then return to the initial window.
        for (int i=0;i<8;i++) {
            SendMessageW(w,WM_SIZE,SIZE_RESTORED,MAKELPARAM(i%2?720:1250,640));
            paint_once(w);
            assert(GetGuiResources(process,GR_GDIOBJECTS)==warm);
        }
        SendMessageW(w,WM_SIZE,SIZE_RESTORED,MAKELPARAM(960,640));
        DestroyWindow(w);
        GdiFlush();
        DWORD end=GetGuiResources(process,GR_GDIOBJECTS);
        printf("Paint: %d trips, %d ms, GDI handles %u -> %u -> %u\n",
               runs,duration,(unsigned)baseline,(unsigned)warm,(unsigned)end);
        // The first Win32 text draw may initialise process-wide font resources.
        if (cycle) assert(end==baseline);
        else baseline=end;
    }
    return 0;
}

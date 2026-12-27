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
        HWND w=CreateWindowW(wc.lpszClassName,L"Paint check",WS_POPUP,0,0,960,640,
                             NULL,NULL,wc.hInstance,NULL);
        assert(w);
        KillTimer(w,1);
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

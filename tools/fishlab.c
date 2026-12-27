#define _WIN32_WINNT 0x0601
#define UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "render/renderer.h"

// This viewer only links the model data and software renderer.
enum { W=1120,H=720, BODY=10, FIN=20, TAIL=30, KIND=40, ROTATE=1, COMPARE, RESET, RANDOMIZE, STAGE };
static const WCHAR *names[]={L"蓝吊鱼",L"小丑鱼",L"黄吊鱼",L"水母",L"绿吊鱼",L"斑马异型",
    L"斗鱼",L"飞角鱼",L"海龟",L"海马",L"金鱼",L"狮子鱼",L"蝶鱼"};
_Static_assert(sizeof names/sizeof *names==SPECIES,"Update the species names");
static const WCHAR *tones[]={L"原色",L"冰蓝",L"珊瑚",L"琥珀",L"薄荷",L"紫晶",L"桃红",L"珍珠"};
static const WCHAR *tails[]={L"标准",L"舒展",L"短尾",L"长尾"};
static const COLORREF colors[]={0,RGB(86,222,255),RGB(255,136,119),RGB(255,211,88),
    RGB(138,242,174),RGB(187,145,255),RGB(255,147,206),RGB(224,238,255)};
static const COLORREF ink=RGB(233,247,255),dim=RGB(146,176,196),mint=RGB(95,235,210),
    dark=RGB(6,15,26),panel=RGB(13,29,45),tile=RGB(23,44,63),active=RGB(15,60,68);
static struct { int kind,body,fin,tail,angle; bool spin; } look={6,1,5,0,0,false};
static uint32_t genes(void) { return look.body | look.fin<<3 | look.tail<<12; }
static HDC dc;
static HBITMAP canvas,old_bitmap;
static DWORD *pixels,mesh[HEIGHT][WIDTH],thumb[SPECIES][52][72],glow[480][628];
static HFONT fonts[4];
static RECT view={0,0,W,H};
static struct { RECT r; int id; } hit[64];
static int count,press,hover,origin,start_angle;
static DWORD tick;

static void box(int x,int y,int w,int h,int radius,COLORREF fill) {
    SetDCBrushColor(dc,fill);
    RoundRect(dc,x,y,x+w+1,y+h+1,radius,radius);
}
static void caption(int x,int y,int w,int h,int size,COLORREF color,bool center,const WCHAR *s) {
    RECT r={x,y,x+w,y+h};
    SelectObject(dc,fonts[size]);
    SetTextColor(dc,color);
    DrawTextW(dc,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|(center?DT_CENTER:DT_LEFT));
}
static void target(int id,int x,int y,int w,int h) {
    assert(count<64);
    hit[count].id=id;
    hit[count++].r=(RECT){x,y,x+w,y+h};
}
static int at(int x,int y) {
    for (int i=count-1;i>=0;i--) if (PtInRect(&hit[i].r,(POINT){x,y})) return hit[i].id;
    return 0;
}
static void chip(int id,int x,int y,int w,int h,bool chosen) {
    target(id,x,y,w,h);
    bool hot=hover==id || press==id;
    box(x,y,w,h,16,chosen?mint:hot?dim:tile);
    if (chosen || hot) box(x+2,y+2,w-4,h-4,13,chosen?active:tile);
}
static void button(int id,int x,int y,int w,const WCHAR *s,bool selected) {
    chip(id,x,y,w,42,selected);
    if (id==RANDOMIZE) box(x,y,w,42,16,hover==id?RGB(147,255,225):mint);
    caption(x,y,w,42,1,id==RANDOMIZE?dark:selected?mint:ink,true,s);
}
static void band(int x,int y,int w,int h,const uint8_t *p) {
    if (x==136 && w==208 && y>=282) return;
    for (int j=0;j<h;j++) for (int i=0;i<w;i++,p+=3)
        mesh[y+j][x+i]=(p[0]<<16)|(p[1]<<8)|p[2];
}
static void render(int kind,int angle,uint32_t ms,uint32_t dna) {
    memset(mesh,0,sizeof mesh);
    reset_damage();
    render_variant(kind,angle,ms,256,dna,band);
}
static void prepare(void) {
    for (int k=0;k<SPECIES;k++) {
        render(k,0,400,0);
        int l=WIDTH,r=0,t=HEIGHT,b=0;
        for (int y=0;y<HEIGHT;y++) for (int x=0;x<WIDTH;x++) if (mesh[y][x]) {
            l=min(l,x); r=max(r,x); t=min(t,y); b=max(b,y);
        }
        assert(r>l && b>t);
        float scale=max((r-l+1)/68.f,(b-t+1)/49.f);
        for (int y=0;y<52;y++) for (int x=0;x<72;x++) {
            int sx=lroundf((l+r)*.5f+(x-36)*scale),sy=lroundf((t+b)*.5f+(y-26)*scale);
            if ((unsigned)sx<WIDTH && (unsigned)sy<HEIGHT) thumb[k][y][x]=mesh[sy][sx];
        }
    }
    for (int y=0;y<480;y++) for (int x=0;x<628;x++) {
        float u=(x-314)/285.f,v=(y-226)/196.f;
        float f=expf(-1.8f*(u*u+v*v));
        float a=(x-314)/199.f,b=(y-384)/23.f,d=sqrtf(a*a+b*b);
        float rim=expf(-fabsf(d-1)*95)*.82f+expf(-fabsf(d-.88f)*64)*.35f;
        float light=expf(-d*d*.9f)*.46f+rim;
        glow[y][x]=((int)(10+4*f+25*light)<<16)|((int)(24+54*f+135*light)<<8)|(int)(39+59*f+130*light);
    }
}
static void stage(DWORD ms) {
    target(STAGE,24,82,628,480);
    GdiFlush();
    for (int y=0;y<480;y++) {
        int d=max(0,17-min(y,479-y)),inset=17-(int)sqrt(289-d*d);
        memcpy(pixels+(82+y)*W+24+inset,glow[y]+inset,(628-2*inset)*sizeof(DWORD));
    }
    render(look.kind,look.angle,ms,press==COMPARE?0:genes());
    // Fixed scale keeps breathing and tail animation independent of framing.
    bool jelly=models[look.kind].motion==JELLY;
    bool horse=models[look.kind].motion==SEAHORSE;
    int zoom=jelly?13:horse?14:16;
    int center=jelly?193:horse?202:217;
    if (jelly && press!=COMPARE) center+=(int[]){0,13,0,26}[look.tail];
    for (int y=0;y<426;y++) {
        int sy=HEIGHT/2+(y-center)*10/zoom;
        if ((unsigned)sy>=HEIGHT) continue;
        for (int x=0;x<628;x++) {
            int sx=WIDTH/2+(x-314)*10/zoom;
            if ((unsigned)sx>=WIDTH) continue;
            DWORD c=mesh[sy][sx];
            if (c) pixels[(y+82)*W+x+24]=c;
        }
    }
    caption(50,96,220,46,3,ink,false,names[look.kind]);
    WCHAR text[96];
    swprintf(text,96,jelly?L"%ls伞盖   ·   %ls触手   ·   %ls":models[look.kind].motion==TURTLE?
             L"%ls体色   ·   %ls四肢与尾巴   ·   %ls":L"%ls体色   ·   %ls鳍色   ·   %ls",tones[look.body],tones[look.fin],tails[look.tail]);
    caption(48,505,408,44,1,press==COMPARE?mint:dim,false,press==COMPARE?L"原始外观":text);
    button(ROTATE,479,506,150,look.spin?L"停止旋转":L"自动旋转",look.spin);
    caption(405,101,222,34,0,dim,true,L"左右拖动旋转模型");
}
static void palette(int y,int id,int selected) {
    bool jelly=models[look.kind].motion==JELLY;
    caption(692,y,200,32,2,ink,false,jelly?(id==BODY?L"伞盖颜色":L"触手颜色"):(id==BODY?L"体色":models[look.kind].motion==TURTLE?L"四肢与尾巴颜色":L"鳍色"));
    for (int i=0;i<8;i++) {
        int x=692+97*(i%4),top=y+42+56*(i/4);
        chip(id+i,x,top,90,48,selected==i);
        if (i) box(x+11,top+14,20,20,20,colors[i]);
        else {
            box(x+11,top+14,20,20,20,dim);
            box(x+14,top+17,14,14,14,selected==i?active:tile);
        }
        caption(x+35,top,49,48,1,selected==i?mint:ink,true,tones[i]);
    }
}
static void draw(DWORD ms) {
    count=0;
    box(0,0,W,H,0,dark);
    caption(26,13,280,55,3,ink,false,L"特征搭配");
    caption(176,18,230,48,1,mint,false,L"F I S H   L A B");
    button(COMPARE,678,20,150,L"按住看原貌",press==COMPARE);
    button(RESET,840,20,100,L"还原",false);
    button(RANDOMIZE,952,20,144,L"随机搭配",false);
    stage(ms);
    box(668,82,428,480,34,panel);
    palette(100,BODY,look.body);
    palette(266,FIN,look.fin);
    bool jelly=models[look.kind].motion==JELLY;
    caption(692,432,150,32,2,ink,false,jelly?L"触手长度":models[look.kind].motion==TURTLE?L"四肢与尾长":models[look.kind].motion==SEAHORSE?L"卷尾长度":L"尾型");
    static const WCHAR *lengths[]={L"原始长度",L"+20%",L"−20%",L"+40%"};
    static const WCHAR *shapes[]={L"原始轮廓",L"宽扇形",L"短圆形",L"流线长尾"};
    caption(934,432,132,32,1,mint,true,models[look.kind].tail_root?shapes[look.tail]:lengths[look.tail]);
    for (int i=0;i<4;i++) {
        int x=692+97*i;
        chip(TAIL+i,x,478,90,58,look.tail==i);
        caption(x,478,90,58,1,look.tail==i?mint:ink,true,tails[i]);
    }
    caption(26,568,130,40,2,ink,false,L"选择品种");
    caption(155,569,510,40,0,dim,false,L"切换品种会保留当前搭配");
    for (int k=0;k<SPECIES;k++) {
        int x=24+1078*k/SPECIES;
        chip(KIND+k,x,609,76,92,look.kind==k);
        caption(x,664,76,32,0,look.kind==k?mint:ink,true,names[k]);
    }
    GdiFlush();
    for (int k=0;k<SPECIES;k++) for (int y=0;y<52;y++) for (int x=0;x<72;x++)
        if (thumb[k][y][x]) pixels[(615+y)*W+26+1078*k/SPECIES+x]=thumb[k][y][x];
}

static void choose(int id) {
    if (id>=KIND && id<KIND+SPECIES) look.kind=id-KIND;
    else if (id>=TAIL && id<TAIL+4) look.tail=id-TAIL;
    else if (id>=FIN && id<FIN+8) look.fin=id-FIN;
    else if (id>=BODY && id<BODY+8) look.body=id-BODY;
    else if (id==ROTATE) look.spin=!look.spin;
    else if (id==RESET) {
        look.body=look.fin=look.tail=look.angle=0;
        look.spin=false;
    } else if (id==RANDOMIZE) {
        uint32_t previous=genes();
        do {
            look.body=rand()%8; look.fin=rand()%8; look.tail=rand()%4;
        } while (genes()==previous);
    }
}
static bool init(void) {
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=W,.biHeight=-H,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    dc=CreateCompatibleDC(NULL);
    canvas=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void **)&pixels,NULL,0);
    if (!dc || !canvas) return false;
    old_bitmap=SelectObject(dc,canvas);
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SelectObject(dc,GetStockObject(NULL_PEN));
    SetBkMode(dc,TRANSPARENT);
    for (int i=0;i<4;i++) fonts[i]=CreateFontW(-(int[]){16,18,21,30}[i],0,0,0,i>=2?700:400,
        0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
    prepare();
    draw(0);
    return true;
}
static void cleanup(void) {
    SelectObject(dc,old_bitmap);
    DeleteDC(dc);
    DeleteObject(canvas);
    for (int i=0;i<4;i++) DeleteObject(fonts[i]);
}
static LRESULT CALLBACK events(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    int x=MulDiv(GET_X_LPARAM(lp)-view.left,W,view.right-view.left);
    int y=MulDiv(GET_Y_LPARAM(lp)-view.top,H,view.bottom-view.top);
    switch (msg) {
    case WM_SIZE: {
        int width=LOWORD(lp),height=HIWORD(lp);
        int a=max(1,min(width,height*W/H)),b=max(1,min(height,width*H/W));
        view.left=(width-a)/2; view.top=(height-b)/2;
        view.right=view.left+a; view.bottom=view.top+b;
        InvalidateRect(w,NULL,FALSE);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: {
        DWORD now=GetTickCount(),dt=min(80u,now-tick);
        tick=now;
        if (IsIconic(w)) return 0;
        if (look.spin) look.angle=(look.angle+36*(int)dt)%360000;
        InvalidateRect(w,NULL,FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN:
        press=at(x,y);
        if (press) SetCapture(w);
        if (press==STAGE) {
            look.spin=false;
            origin=x; start_angle=look.angle;
        }
        break;
    case WM_MOUSEMOVE:
        hover=at(x,y);
        if (press==STAGE) look.angle=(start_angle+(x-origin)*500)%360000;
        SetCursor(LoadCursor(NULL,hover==STAGE?IDC_SIZEWE:hover?IDC_HAND:IDC_ARROW));
        break;
    case WM_LBUTTONUP:
        if (press && press==at(x,y)) choose(press);
        press=0;
        if (GetCapture()==w) ReleaseCapture();
        break;
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED: press=0; break;
    case WM_KEYDOWN:
        if (wp==VK_ESCAPE) { DestroyWindow(w); return 0; }
        if (wp==VK_LEFT || wp==VK_RIGHT) look.kind=(look.kind+SPECIES+(wp==VK_RIGHT?1:-1))%SPECIES;
        if (wp==VK_SPACE && !(lp&(1L<<30))) choose(RANDOMIZE);
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC out=BeginPaint(w,&ps);
        draw(GetTickCount());
        RECT client;
        GetClientRect(w,&client);
        int state=SaveDC(out);
        ExcludeClipRect(out,view.left,view.top,view.right,view.bottom);
        FillRect(out,&client,GetStockObject(BLACK_BRUSH));
        RestoreDC(out,state);
        SetStretchBltMode(out,HALFTONE);
        SetBrushOrgEx(out,0,0,NULL);
        StretchBlt(out,view.left,view.top,view.right-view.left,view.bottom-view.top,dc,0,0,W,H,SRCCOPY);
        EndPaint(w,&ps);
        return 0;
    }
    case WM_DESTROY: KillTimer(w,1); PostQuitMessage(0); return 0;
    default: return DefWindowProcW(w,msg,wp,lp);
    }
    InvalidateRect(w,NULL,FALSE);
    return 0;
}
static HWND create_window(HINSTANCE app) {
    WNDCLASSW wc={.lpfnWndProc=events,.hInstance=app,.lpszClassName=L"CyberFishTraitLab",
        .hCursor=LoadCursor(NULL,IDC_ARROW)};
    if (!RegisterClassW(&wc)) return NULL;
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    int width=min(W,min(area.right-area.left-32,(area.bottom-area.top-64)*W/H));
    RECT r={0,0,width,width*H/W};
    AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
    return CreateWindowW(wc.lpszClassName,L"FishLab  /  特征搭配",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,NULL,NULL,app,NULL);
}
#ifndef LAB_TEST
int WINAPI WinMain(HINSTANCE app,HINSTANCE prev,LPSTR args,int visible) {
    (void)prev; (void)args;
    SetProcessDPIAware();
    srand(GetTickCount());
    if (!init()) return 1;
    HWND w=create_window(app);
    if (!w) { cleanup(); return 1; }
    tick=GetTickCount();
    SetTimer(w,1,32,NULL);
    ShowWindow(w,visible);
    MSG msg;
    while (GetMessageW(&msg,NULL,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    cleanup();
    return 0;
}
#endif

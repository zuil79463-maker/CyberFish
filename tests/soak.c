// Optional Windows burn-in. Run after building the simulator, without a save file.
// Arguments: duration in seconds, deterministic seed, optional species (-1 = mixed).
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "render/renderer.h"
static unsigned long long bytes;
static void emit(int x,int y,int w,int h,const uint8_t *b) {
    assert(b && x>=0 && y>=0 && x+w<=2*WIDTH && y+h<=2*HEIGHT);
    bytes+=(unsigned)w*h*2;
}
int main(int argc,char **argv) {
    int seconds=argc>1?atoi(argv[1]):60;
    unsigned seed=argc>2?(unsigned)atoi(argv[2]):1234;
    int kind=argc>3?atoi(argv[3]):-1;
    if (seconds<1 || seconds>7200 || kind<-1 || kind>=SPECIES) return 2;
    Aquarium a;
    int types[SPECIES];
    for (int i=0;i<SPECIES;i++) types[i]=kind<0?i:kind;
    assert(aquarium_stock(&a,seed,types,SPECIES));
    int frames=0,turns=0,max_step=0,late=0;
    LARGE_INTEGER freq,start,end;
    QueryPerformanceFrequency(&freq);
    double total=0,worst=0;
    ULONGLONG begin=GetTickCount64(),deadline=begin+seconds*1000ULL;
    while (GetTickCount64()<deadline) {
        int ms=frames*16;
        MotionInput tilt={sine_mdeg(ms%12000*30)*2,sine_mdeg(ms%18000*20)*2,true};
        Aquarium last=a;
        QueryPerformanceCounter(&start);
        aquarium_step(&a,16,tilt);
        render_desktop(&a,NULL,emit);
        QueryPerformanceCounter(&end);
        double dt=(end.QuadPart-start.QuadPart)*1000.0/freq.QuadPart;
        total+=dt;
        if (dt>worst) worst=dt;
        if (dt>16) late++;
        for (int i=0;i<SPECIES;i++) {
            FishInstance *f=a.fish+i,*p=last.fish+i;
            assert(f->x>=f->margin_x*UNIT && f->x<=(TANK_W-f->margin_x)*UNIT);
            assert(f->y>=f->margin_y*UNIT && f->y<=(TANK_H-f->margin_y)*UNIT);
            assert(abs(f->pitch)<=6000 && f->z>=0 && f->z<=255*UNIT);
            if (f->arc && !p->arc) turns++;
            int d=abs(f->x-p->x)+abs(f->y-p->y);
            if (d>max_step) max_step=d;
        }
        frames++;
        ULONGLONG next=begin+frames*16ULL,now=GetTickCount64();
        if (next>now) Sleep((DWORD)(next-now));
    }
    printf("seed %u species %d frames %d turns %d max L1 step %.2f px mean %.3f ms peak %.3f ms late %d bytes/frame %u\n",
           seed,kind,frames,turns,max_step/(double)UNIT,total/frames,worst,late,(unsigned)(bytes/frames));
    return 0;
}

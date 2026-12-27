// Optional Windows burn-in. Run after building the simulator, without a save file.
// Arguments: duration in seconds, deterministic seed, optional species (-1 = mixed).
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "render/renderer.h"
#include "game.h"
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
    bool feeding=argc>4 && atoi(argv[4]);
    Game g;
    game_new(&g,1800000000);
    Food food={0};
    srand(seed);
    g.coins=5000;
    g.stock[0]=3000;
    int served=0;
    while (g.tank.count<TANK_CAPACITY) assert(!buy(&g,g.tank.count%SPECIES));
    Aquarium *a=&g.tank;
    int types[TANK_CAPACITY];
    for (int i=0;i<TANK_CAPACITY;i++) types[i]=kind<0?i%SPECIES:kind;
    assert(aquarium_stock(a,seed,types,TANK_CAPACITY));
    for (int i=0;i<TANK_CAPACITY;i++) {
        g.pet[i].species=types[i];
        g.pet[i].age=14*DAY;
        if (feeding) refresh_pet(&g,i);
    }
    int frames=0,turns=0,max_step=0,late=0;
    LARGE_INTEGER freq,start,end;
    QueryPerformanceFrequency(&freq);
    double total=0,worst=0;
    ULONGLONG begin=GetTickCount64(),deadline=begin+seconds*1000ULL;
    while (GetTickCount64()<deadline) {
        int ms=frames*16;
        MotionInput tilt={sine_mdeg(ms%12000*30)*2,sine_mdeg(ms%18000*20)*2,true};
        Aquarium last=*a;
        if (feeding && frames%250==0) {
            // Simulate appetite to keep the whole school actively feeding.
            for (int i=0;i<TANK_CAPACITY;i++) g.pet[i].full/=2;
            int x=40+rand()%(TANK_W-80);
            int y=40+rand()%(TANK_H-80);
            assert(feed(&g,&food,x,y,0));
            served++;
            assert(game_valid(&g));
        }
        QueryPerformanceCounter(&start);
        if (feeding) swim(&g,&food,16,tilt);
        else aquarium_step(a,16,tilt);
        render_desktop(a,feeding?food.jaw:NULL,emit);
        QueryPerformanceCounter(&end);
        double dt=(end.QuadPart-start.QuadPart)*1000.0/freq.QuadPart;
        total+=dt;
        if (dt>worst) worst=dt;
        if (dt>16) late++;
        for (int i=0;i<TANK_CAPACITY;i++) {
            FishInstance *f=a->fish+i,*p=last.fish+i;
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
    if (feeding) {
        int swallowed=0;
        for (int i=0;i<TANK_CAPACITY;i++) swallowed+=(int)(g.pet[i].xp/5);
        assert(swallowed<=served*GRAINS && g.stock[0]==3000-served);
        printf("served %d swallowed %d of %d grains\n",served,swallowed,served*GRAINS);
    }
    printf("seed %u species %d frames %d turns %d max L1 step %.2f px mean %.3f ms peak %.3f ms late %d bytes/frame %u\n",
           seed,kind,frames,turns,max_step/(double)UNIT,total/frames,worst,late,(unsigned)(bytes/frames));
    return 0;
}

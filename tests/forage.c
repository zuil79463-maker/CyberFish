// One hungry fish, one sinking pellet. Include both headings and altitude errors.
#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void school(int trials) {
    int total=0, turns=0, complete=0;
    for (int n=0;n<trials;n++) {
        Game g;
        game_new(&g,1800000000);
        g.coins=1000+(TANK_CAPACITY-STARTERS)*PRICE;
        srand(n+123);
        for (int i=3;i<TANK_CAPACITY;i++) assert(!buy(&g,i%SPECIES));
        for (int i=0;i<TANK_CAPACITY;i++) {
            g.pet[i].age=10*DAY;
            g.pet[i].full=80;
            refresh_pet(&g,i);
        }
        Food food={0};
        g.stock[0]=1;
        assert(feed(&g,&food,240+rand()%480,120+rand()%300,0));
        for (int t=0;t<20000 && food.batch[0].active;t+=16) {
            Aquarium last=g.tank;
            swim(&g,&food,16,(MotionInput){0});
            for (int j=0;j<TANK_CAPACITY;j++)
                if (!last.fish[j].arc && g.tank.fish[j].arc) turns++;
        }
        int fed=0;
        for (int i=0;i<TANK_CAPACITY;i++) {
            assert(g.pet[i].xp==0 || g.pet[i].xp==5);
            fed+=g.pet[i].xp==5;
        }
        assert(g.coins==1000+(fed?2:0) && fed<=GRAINS && !g.stock[0]);
        complete+=fed==GRAINS;
        total+=fed;
    }
    assert(total>=trials*GRAINS*95/100);
    printf("school: %d/%d eaten, %d complete, %d turns\n",total,trials*GRAINS,complete,turns);
}
int main(int argc,char **argv) {
    int trials=argc>1?atoi(argv[1]):200;
    if (trials<100 || trials>100000) return 2;
    school(trials);
    int total=0, turns=0, time=0;
    for (int k=0;k<SPECIES;k++) {
        int eaten=0, arcs=0;
        for (int sample=0;sample<100;sample++) {
            Game g;
            game_new(&g,1800000000);
            g.pet[0].species=k;
            g.pet[0].age=14*DAY;
            g.pet[0].full=30;
            int type=k;
            assert(aquarium_stock(&g.tank,4400+sample,&type,1));
            FishInstance *f=g.tank.fish;
            f->uid=g.pet[0].uid;
            f->x=480*UNIT;
            f->y=(k==5?520:320)*UNIT;
            f->yaw=f->turn=sample%2?0:180000;
            refresh_pet(&g,0);
            Food food={0};
            food.batch[0].active=true;
            Grain *z=food.batch[0].grain;
            *z=(Grain){.live=true,.origin_x=300+sample*71%361,
                .origin_y=f->y/UNIT-90+sample*37%181,.sink=6+sample%10,.radius=4};
            for (int t=0;t<20000;t+=16) {
                int arc=f->arc;
                bool swallowed=swim(&g,&food,16,(MotionInput){0});
                if (!arc && f->arc) arcs++;
                if (swallowed) { eaten++; time+=t+16; break; }
                if (!z->live) break;
            }
        }
        printf("%2d: %d/100, %d turns\n",k,eaten,arcs);
        total+=eaten;
        turns+=arcs;
    }
    assert(total>=1270 && turns<1200);
    printf("20s: %d/1300, %d turns, mean success time %d ms\n",total,turns,time/(total?total:1));
    return 0;
}

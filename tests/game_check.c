#include <assert.h>
#include <string.h>
#include "saves.h"
#include "render/renderer.h"
static void band(int x, int y, int w, int h, const uint8_t *bytes) {
    assert(x >= 0 && y >= 0 && x + w <= WIDTH && y + h <= HEIGHT && bytes);
}
static void check_progress_and_drift(void) {
    const int costs[] = {20,26,34,44,57,74,96,125,163,212,276,359,467,607,789,
                         1026,1334,1734,2254,2930,2930,2930,2930,2930,
                         2930,2930,2930,2930,2930};
    Pet p = {0};
    for (int lv=1; lv<30; lv++) {
        Experience xp = experience(&p);
        assert(xp.level==lv && xp.earned==0 && xp.required==costs[lv-1]);
        p.xp+=xp.required-1;
        assert(experience(&p).earned==xp.required-1 && level(&p)==lv);
        p.xp++;
    }
    assert(level(&p)==30 && experience(&p).required==0);
    assert(p.xp == 38997LL);
    assert(migrate_xp(30, 1) == 30 && migrate_xp(1350, 1) == 12627);
    assert(migrate_xp(20971500, 2) == 12627);
    assert(migrate_xp(10737418220LL, 2) == 38997);
    Game a,b;
    game_new(&a,1800000000);
    for(int j=0;j<3;j++)a.pet[j].full=100;
    b=a;
    Food f={0};
    assert(!feed(&a,&f,480,260,0));
    a.stock[0]=1;
    assert(feed(&a,&f,480,260,0) && !a.stock[0]);
    Food other=f;
    for(int j=0;j<20;j++)swim(&a,&f,50,(MotionInput){0});
    for(int j=0;j<10;j++)swim(&b,&other,100,(MotionInput){0});
    int high=0,low=TANK_H;
    for(int j=0;j<GRAINS;j++){
        Grain z=f.batch[0].grain[j],w=other.batch[0].grain[j];
        assert(z.x==w.x && z.y==w.y);
        if(z.y>high)high=z.y;
        if(z.y<low)low=z.y;
    }
    assert(high-low>3 && abs(f.batch[0].grain[2].x-f.batch[0].grain[3].x)>30);
    for(int j=0;j<140;j++)swim(&a,&f,100,(MotionInput){0});
    assert(f.batch[0].active && f.batch[0].grain[0].live);
    Grain *z=&f.batch[0].grain[0];
    for (int j=0;j<1200 && !z->expires_ms;j++) swim(&a,&f,100,(MotionInput){0});
    assert(z->live && z->expires_ms && z->y==TANK_H-4);
    int landed_x=z->x;
    for (int j=0;j<49;j++) swim(&a,&f,100,(MotionInput){0});
    swim(&a,&f,99,(MotionInput){0});
    assert(z->live && z->x==landed_x && z->y==TANK_H-4);
    swim(&a,&f,1,(MotionInput){0});
    assert(!z->live);
    for (int j=0;j<1200;j++) swim(&a,&f,100,(MotionInput){0});
    assert(!f.batch[0].active);
    puts("PASS: XP boundaries 1-30, staggered scatter, drag, time step independence and expiry");
}
static void check_bite(void) {
    Game g;
    game_new(&g,1800000000);
    Food food={0};
    FishInstance *f=g.tank.fish;
    f->yaw=0;
    f->pitch=0;
    g.pet[1].full=g.pet[2].full=100;
    Serving *serving=food.batch;
    serving->active=true;
    Grain *z=serving->grain;
    *z=(Grain){.live=true,.origin_x=f->x/UNIT+20,.origin_y=f->y/UNIT,.radius=4};
    assert(!swim(&g,&food,0,(MotionInput){0}));
    assert(z->live && !z->eater);
    mouth_position(f,0,&z->origin_x,&z->origin_y);
    z->origin_x-=8;
    f[1].x=f->x;
    f[1].y=f->y;
    f[1].yaw=0;
    f[1].scale=f->scale;
    g.pet[1].full=80;
    assert(!swim(&g,&food,0,(MotionInput){0}));
    assert(z->eater==g.pet[0].uid);
    for(int i=0;i<6;i++) swim(&g,&food,50,(MotionInput){0});
    assert(food.jaw[0]==256 && !food.jaw[1] && z->live);
    for(int i=0;i<6;i++) swim(&g,&food,50,(MotionInput){0});
    assert(!z->live && g.pet[0].xp==5 && !g.pet[1].xp && g.coins==102);
    puts("PASS: no tail pickup, two nearby fish, one swallow and one reward");
}
static void check_life(void) {
    Game g,saved;
    int64_t start=1800000000;
    game_new(&g,start);
    assert(paths(L"build-host"));
    assert(!transfer(&g,2));
    g.pet[0].health=3;
    g.pet[0].full=0;
    FishInstance before=g.tank.fish[0];
    g.pet[0].age=3599;
    g.pet[0].name[0]='A';
    assert(advance(&g,start+1));
    assert(g.pet[0].health==1 && !g.pet[0].slept && !g.tank.fish[0].pace);
    assert(transfer(&g,0) && !swap_pet(&g,0,0));
    FishInstance f=g.tank.fish[0];
    Food food={0};
    assert(f.x==before.x && f.y==before.y && f.yaw==before.yaw);
    for (int i=0;i<40;i++) {
        int y=g.tank.fish[0].y;
        swim(&g,&food,100,(MotionInput){0});
        assert(g.tank.fish[0].x==f.x && g.tank.fish[0].y>y &&
               g.tank.fish[0].y-y<=24*UNIT/10);
    }
    assert(write_save(&g) && read_save(primary,&saved));
    Food resumed={0};
    swim(&saved,&resumed,100,(MotionInput){0});
    swim(&g,&food,100,(MotionInput){0});
    assert(saved.tank.fish[0].y==g.tank.fish[0].y);
    int wake_y=saved.tank.fish[0].y;
    saved.stock[2]=1;
    assert(revive(&saved,0) && saved.tank.fish[0].y==wake_y && saved.tank.fish[0].pace);
    for (int i=0;i<300;i++) swim(&g,&food,100,(MotionInput){0});
    int low=g.tank.fish[0].y,high=low;
    for (int i=0;i<120;i++) {
        swim(&g,&food,100,(MotionInput){0});
        int y=g.tank.fish[0].y;
        assert(f.x==g.tank.fish[0].x && abs(y-f.ty*UNIT)<=6*UNIT);
        if (y<low) low=y;
        if (y>high) high=y;
    }
    assert(low>520*UNIT && high-low>11*UNIT && high<(TANK_H-f.margin_y)*UNIT);
    advance(&g,start+1+DAY);
    assert(g.pet[0].slept==DAY && write_save(&g) && read_save(primary,&saved));
    assert(saved.pet[0].slept==DAY && !revive(&saved,0));
    saved.stock[2]=1;
    assert(revive(&saved,0) && !saved.stock[2] && !saved.pet[0].slept && saved.pet[0].full==15);
    assert(saved.pet[0].health==16 && saved.pet[0].xp==5 && saved.tank.fish[0].pace);
    advance(&g,start+1+SLEEP_LIMIT);
    assert(!g.drops && g.tank.count==2 && g.pet[0].slept==SLEEP_LIMIT);
    assert(advance(&g,g.stamp+1) && g.drops==1 && g.tank.count==1 && g.pet[0].uid==2);
    assert(g.drop[0].pet.uid==1 && g.drop[0].pet.age==3600+SLEEP_LIMIT && g.drop[0].pet.name[0]=='A');
    assert(game_valid(&g) && g.pet[1].uid==3 && g.stored==1);
    advance(&g,start+365*DAY);
    assert(!g.tank.count && g.drops==2 && g.pet[0].uid==3 && g.pet[0].age==0);
    assert(write_save(&g) && read_save(primary,&saved) && saved.drops==2);
    Snapshot v5={.version=5,.game=g};
    v5.game.stock[2]=1;
    v5.crc=checksum(&v5.game,offsetof(Game,meal));
    FILE *prior=_wfopen(primary,L"wb");
    assert(prior && fwrite(&v5,8+offsetof(Game,meal),1,prior)==1);
    fclose(prior);
    Game restored;
    assert(read_save(primary,&restored) && restored.drops==2 && restored.meal==2);
    assert(collect_drop(&saved,1) && !collect_drop(&saved,1) && saved.stock[2]==1);
    assert(collect_drop(&saved,0) && !saved.drops && saved.stock[2]==2);
    assert(!transfer(&saved,0) && saved.tank.count==1 && game_valid(&saved));
    assert(!buy(&g,0) && game_valid(&g) && g.tank.count==1);
    game_new(&g,start);
    g.pet[0].full=0;
    food=(Food){0};
    food.batch[0]=(Serving){.type=2,.active=true};
    food.batch[0].grain[0]=(Grain){.live=true,.eater=g.pet[0].uid,.bite_ms=BITE_MS-1};
    assert(swim(&g,&food,1,(MotionInput){0}) && g.pet[0].full==15);
    puts("PASS: sleep, 36-hour boundary, revival, persistent drops, empty tank and stored pets");
}
static void check_rates(void) {
    Game g;
    game_new(&g,1800000000);
    int size=g.tank.fish[0].growth;
    g.coins=0;
    assert(upgrade_price(g.pet)==1 && upgrade(&g,0) && !g.pet[0].xp);
    g.coins=10000;
    assert(!upgrade(&g,0) && g.coins==9999 && upgrade_price(g.pet)==2);
    g.pet[0].xp++;
    assert(upgrade_price(g.pet)==1 && !upgrade(&g,0) && g.pet[0].xp==46);
    assert(g.tank.fish[0].growth>size);
    g.pet[0].age=14*DAY;
    refresh_pet(&g,0);
    assert(g.tank.fish[0].growth>size+20);
    while (level(g.pet)<MAX_LEVEL) assert(!upgrade(&g,0));
    assert(upgrade(&g,0) && !upgrade_price(g.pet) && g.tank.fish[0].growth==100);
    assert(migrate_xp(134583,4)==38997 && migrate_xp(12627+1905,4)==12627+1465);
    for (int high=15;high<=30;high++) {
        game_new(&g,1800000000);
        assert(!buy(&g,0));
        g.coins=10000;
        g.pet[0].xp=g.pet[3].xp=2560;
        while (level(g.pet)<high) assert(!upgrade(&g,0));
        g.pet[0].age=10*DAY;
        g.pet[3].age=10*DAY-1;
        assert(breed(&g,0,3));
        g.pet[3].age++;
        int fee=high>=26?20:high>=21?30:50, hours=high>=26?18:high>=21?12:6;
        g.coins=fee-1;
        assert(breed(&g,0,3) && !g.hatch);
        g.coins++;
        assert(!breed(&g,3,0) && !g.coins && g.hatch==g.stamp+hours*3600);
        advance(&g,g.hatch-1);
        assert(g.hatch && g.tank.count==4);
        assert(advance(&g,g.hatch) && !g.hatch && g.tank.count==5);
    }
    puts("PASS: gold rounding and growth, v4 progress, age 10 and higher-parent levels 15-30");
}
int main(void) {
    Game legacy;
    FILE *fixture=fopen("build-host/legacy-check.dat","rb");
    if (fixture) {
        fclose(fixture);
        assert(read_save(L"build-host/legacy-check.dat",&legacy) && legacy.legacy_grace);
    }
    check_life();
    check_rates();
    check_progress_and_drift();
    check_bite();
    Game g;
    int64_t start = 1800000000;
    game_new(&g, start);
    assert(game_valid(&g) && g.coins == 100 && g.tank.count == 3);
    Food food = {0};
    g.stock[0]=2;
    int mx,my;
    mouth_position(&g.tank.fish[0],0,&mx,&my);
    assert(feed(&g, &food, mx, my, 0));
    assert(!swim(&g, &food, 50, (MotionInput){0}));
    Grain *first=&food.batch[0].grain[0];
    assert(first->live && first->eater==g.pet[0].uid);
    for (int i=0;i<6;i++) assert(!swim(&g,&food,50,(MotionInput){0}));
    assert(food.jaw[0]==256 && first->live && !g.pet[0].xp && g.coins==100);
    render_feeding(&g.tank,food.jaw,band);
    for (int i=0;i<5;i++) assert(!swim(&g,&food,50,(MotionInput){0}));
    assert(swim(&g,&food,50,(MotionInput){0}));
    assert(!first->live && !food.jaw[0] && g.pet[0].xp == 5 && g.coins == 102);
    assert(!feed(&g, &food, 330, 245, 0));
    for (int i = 0; i < 47; i++)
        swim(&g, &food, 50, (MotionInput){0});
    assert(feed(&g, &food, 330, 245, 0));
    assert(!buy(&g, 0) && g.coins == 2 && buy(&g, 1));
    assert(!transfer(&g, 0) && g.pet[3].uid == 1 && game_valid(&g));
    assert(advance(&g, start + DAY) && g.pet[3].age == 0 && g.pet[0].age == DAY);
    assert(!advance(&g, start) && !transfer(&g, 3) && g.pet[3].uid == 1);
    g.pet[0].age = g.pet[3].age = 14 * DAY;
    g.pet[0].full = g.pet[3].full = 90;
    g.pet[0].xp = 2559;
    g.pet[3].xp = 2560;
    g.coins = 100;
    assert(level(g.pet) == 14 && level(g.pet + 3) == 15 && breed(&g, 0, 3) && breed(&g, 3, 0));
    g.pet[0].xp++;
    g.pet[0].full = g.pet[3].full = 0;
    g.pet[0].health = 69;
    assert(breed(&g, 0, 3) && breed(&g, 3, 0) && g.coins == 100 && !g.hatch);
    g.pet[0].health = g.pet[3].health = 70;
    assert(!breed(&g, 0, 3) && g.coins == 50 && breed(&g, 0, 3));
    assert(advance(&g, start + 2 * DAY) && g.tank.count == 5 && g.pet[4].parents[1] == 1);
    Game unattended=g;
    assert(advance(&unattended,start+30*DAY) && !unattended.tank.count && unattended.drops==5);
    assert(paths(L"build-host"));
    assert(migrate_xp(5170708,3)==38997 && migrate_xp(11763,3)==2560);
    // Import legacy layouts and reopen each v5 save.
    for (unsigned version=2; version<=4; ++version) {
        Snapshot old = {.version = version, .game = g};
        assert(!transfer(&old.game, 4));
        old.game.pet[0].xp = version==2 ? 40 : version==3 ? 35 : 33;
        old.game.pet[4].xp = version==2 ? 20971500 : version==3 ? 134456 : 12627;
        old.crc = checksum(&old.game, LEGACY_SIZE);
        FILE *fixture = _wfopen(primary, L"wb");
        assert(fixture && fwrite(&old,8+LEGACY_SIZE,1,fixture)==1);
        fclose(fixture);
        Game loaded;
        assert(read_save(primary,&loaded));
        assert(loaded.pet[0].xp == 33 && level(loaded.pet+4) == 21);
        Game grace=loaded;
        assert(grace.legacy_grace && advance(&grace,grace.stamp+30*DAY));
        assert(!grace.drops && grace.pet[0].health==1 && !grace.pet[0].slept && !grace.legacy_grace);
        assert(write_save(&loaded) && read_save(primary,&loaded));
        assert(loaded.pet[0].xp == 33 && loaded.pet[4].xp == 12627);
    }
    puts("PASS: v1/v2/v3/v4 XP migration, stored pets and v6 reload");
    g.pet[1].xp = 134583LL;
    assert(write_save(&g));
    int coins = g.coins;
    g.coins++;
    assert(write_save(&g));
    FILE *fp = _wfopen(primary, L"wb");
    assert(fp);
    fputc(0, fp);
    fclose(fp);
    assert(!read_save(primary, &g) && read_save(backup, &g) && g.coins == coins && g.pet[1].xp == 134583LL);
    assert(write_save(&g));
    game_new(&g, start);
    g.coins = 10000;
    for (int i = 0; i < BOX; i++) {
        assert(!buy(&g, i % SPECIES));
        assert(!transfer(&g, 3));
    }
    assert(g.stored == 15 && transfer(&g, 1));
    uint32_t uid = g.pet[0].uid;
    assert(swap_pet(&g, 0, 14) && g.pet[g.tank.count + 14].uid == uid && game_valid(&g));
    while (g.tank.count < SPECIES)
        assert(!buy(&g, 0));
    assert(buy(&g, 1) && game_valid(&g));
    for (int k = 0; k < SPECIES; k++) {
        int types[SPECIES];
        for (int j = 0; j < SPECIES; j++)
            types[j] = k;
        Aquarium a;
        assert(aquarium_stock(&a, 1234, types, SPECIES));
        for (int t = 0; t < 12000; t++) {
            aquarium_step(&a, 50, (MotionInput){0});
            if (t % 200 == 0)
                render_aquarium(&a, band);
        }
    }
    game_new(&g, start);
    g.coins = 9999;
    g.stock[0]=480;
    for (int i = 3; i < SPECIES; i++)
        assert(!buy(&g, i));
    food = (Food){0};
    for (int t = 0; t < 144000; t++) {
        if (t % 20 == 0)
            advance(&g, start + t / 20);
        if (t % 300 == 0)
            feed(&g, &food, 480, 250, 0);
        swim(&g, &food, 50, (MotionInput){0});
        if (t % 100 == 0) {
            assert(game_valid(&g));
            render_aquarium(&g.tank, band);
        }
    }
    puts("PASS: 2 simulated hours with 13 pets, feeding and periodic render");
    puts("PASS: feeding, purchases, storage, 14/15, offline hatch, backup recovery, 13 "
         "same-species schools");
    return 0;
}
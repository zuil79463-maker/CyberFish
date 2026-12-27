#include <limits.h>
#include <assert.h>
#include <string.h>
#include "saves.h"
#include "render/renderer.h"
// Generate a legacy payload with only the newest 24 records.
static void pack_old_log(Game *out,const Game *src) {
    *out=*src;
    if (out->journal.events>OLD_EVENTS) out->journal.events=OLD_EVENTS;
    memcpy((unsigned char *)out+offsetof(Game,hatched)-LOG_DELTA,src->hatched,sizeof src->hatched);
}
static void old_fixture(const Snapshot *source) {
    Game packed;
    pack_old_log(&packed,&source->game);
    const Game *g=&packed;
    OldSlots old={.tank={.count=g->tank.count,.camera=g->tank.camera,.random=g->tank.random}};
    memcpy(old.tank.fish,g->tank.fish,sizeof old.tank.fish);
    memcpy(old.pet,g->pet,sizeof old.pet);
    unsigned v=source->version;
    size_t end=v<5?offsetof(Game,incubation):v==5?offsetof(Game,meal):
               v==6?offsetof(Game,journal):v==7?offsetof(Game,hatched)-LOG_DELTA:V14_SIZE;
    unsigned char raw[sizeof(Game)-SLOT_DELTA];
    memcpy(raw,&old,sizeof old);
    memcpy(raw+sizeof old,(const unsigned char *)g+offsetof(Game,stored),end-offsetof(Game,stored));
    size_t len=end-SLOT_DELTA;
    uint32_t header[]={v,checksum(raw,len)};
    FILE *file=_wfopen(primary,L"wb");
    assert(file && fwrite(header,sizeof header,1,file)==1 && fwrite(raw,len,1,file)==1);
    fclose(file);
}
static void v13_fixture(const Game *src) {
    Game packed;
    pack_old_log(&packed,src);
    const Game *g=&packed;
    const size_t prefix=offsetof(Game,pet)+45*sizeof(Pet);
    unsigned char raw[V14_SIZE-15*sizeof(Pet)];
    memcpy(raw,g,prefix);
    memcpy(raw+prefix,&g->stored,sizeof raw-prefix);
    uint32_t header[]={13,checksum(raw,sizeof raw)};
    FILE *file=_wfopen(primary,L"wb");
    assert(file && fwrite(header,sizeof header,1,file)==1 && fwrite(raw,sizeof raw,1,file)==1);
    fclose(file);
}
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
    old_fixture(&v5);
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
static void check_hatch_cooldown(void) {
    Game g;
    {
        game_new(&g,1800000000);
        assert(!buy(&g,0));
        g.coins=100;
        g.pet[0].age=g.pet[3].age=10*DAY;
        g.pet[0].xp=g.pet[3].xp=2560;
        assert(breeding_error(&g,0,0) && !breeding_error(&g,3,0));
        int64_t ready=g.stamp+DAY;
        assert(!breed(&g,0,3) && g.coins==50);
        assert(g.pet[0].cooldown==ready && g.pet[3].cooldown==ready);
        assert(advance(&g,g.hatch) && g.tank.count==5);
        assert(!g.parents[0] && !g.parents[1] && (g.journal.awards & (1u<<5)));
        advance(&g,ready-1);
        assert(breeding_error(&g,0,3));
        advance(&g,ready);
        assert(!breeding_error(&g,0,3));
    }
    puts("PASS: first hatch award and cooldown");
}
static void check_log_history(void) {
    Game g,loaded;
    game_new(&g,1800000000);
    g.hatched[0][FIN]=32;
    for (int i=0;i<EVENTS+10;i++) log_event(&g,g.stamp+i,COLLECTED,i,0);
    assert(g.journal.events==EVENTS && g.journal.log[EVENTS-1].value==10);
    assert(write_save(&g) && read_save(primary,&loaded));
    assert(loaded.journal.events==EVENTS && !memcmp(g.journal.log,loaded.journal.log,sizeof g.journal.log));
    Snapshot old={.version=14};
    pack_old_log(&old.game,&g);
    old.crc=checksum(&old.game,V14_SIZE);
    FILE *file=_wfopen(primary,L"wb");
    assert(file && fwrite(&old,offsetof(Snapshot,game)+V14_SIZE,1,file)==1);
    fclose(file);
    assert(read_save(primary,&loaded) && loaded.journal.events==24);
    assert(!memcmp(g.journal.log,loaded.journal.log,24*sizeof(Event)) && loaded.hatched[0][FIN]==32);
    puts("PASS: 128 events, newest first, v14 log and hatch masks");
}
static void check_blind_box(void) {
    Game g;
    game_new(&g,1800000000);
    g.coins=49;
    assert(buy_blind_box(&g) && g.coins==49 && g.tank.count==STARTERS);
    g.coins=5000;
    while (g.tank.count<TANK_CAPACITY-1) assert(!buy(&g,0));
    g.hatch=g.stamp+3600;
    int balance=g.coins;
    assert(buy_blind_box(&g) && g.coins==balance);
    g.hatch=0;
    assert(!buy_blind_box(&g) && buy_blind_box(&g) && g.coins==balance-50);
    assert(g.box_prize.uid && g.tank.count==TANK_CAPACITY-1);
    assert(buy(&g,0) && g.coins==balance-50 && game_valid(&g));
    g.hatch=g.stamp+3600;
    assert(!game_valid(&g));
    g.hatch=0;
    uint32_t pending=g.box_prize.uid;
    g.box_prize.uid=g.pet[0].uid;
    assert(!game_valid(&g));
    g.box_prize.uid=pending;
    Game loaded;
    assert(write_save(&g) && read_save(primary,&loaded));
    assert(!memcmp(&g.box_prize,&loaded.box_prize,sizeof(Pet)));
    assert(!resolve_box(&loaded,false) && loaded.coins==balance && !loaded.box_prize.uid);
    assert(resolve_box(&loaded,false) && loaded.coins==balance);
    assert(!resolve_box(&g,true) && g.tank.count==TANK_CAPACITY && buy_blind_box(&g));
    Snapshot prior={.version=15,.game=g};
    prior.crc=checksum(&prior.game,V15_SIZE);
    FILE *fp=_wfopen(primary,L"wb");
    assert(fp && fwrite(&prior,offsetof(Snapshot,game)+V15_SIZE,1,fp)==1);
    fclose(fp);
    assert(read_save(primary,&loaded) && !loaded.box_prize.uid && loaded.tank.count==TANK_CAPACITY);
    game_new(&g,1800000000);
    g.coins=5000;
    while (g.tank.count<TANK_CAPACITY-2) assert(!buy(&g,0));
    g.hatch=g.stamp+3600;
    assert(!buy_blind_box(&g) && game_valid(&g));
    assert(advance(&g,g.hatch) && g.tank.count==TANK_CAPACITY-1 && game_valid(&g));
    assert(!resolve_box(&g,true) && g.tank.count==TANK_CAPACITY && game_valid(&g));
    unsigned seen=0;
    int counts[4]={0};
    for (int i=0;i<3000;i++) {
        game_new(&g,1800000000);
        g.coins=50;
        g.journal.egg=4;
        assert(!buy_blind_box(&g) && !g.coins && g.tank.count==STARTERS);
        assert(!resolve_box(&g,true) && g.tank.count==STARTERS+1 && !g.box_prize.uid);
        const Pet *p=&g.pet[STARTERS];
        unsigned dna=p->genes;
        assert(dna && !(dna&~ACTIVE_GENES) && species_unlocked(&g,p->species));
        assert(g.journal.egg==4 && !g.journal.total && !g.hatched[p->species][BODY] && !g.hatched[p->species][FIN]);
        assert(g.journal.log[0].kind==ARRIVAL && g.journal.log[0].value==(int)p->uid);
        seen|=1u<<p->species;
        counts[!!gene(dna,BODY)+!!gene(dna,FIN)+!!gene(dna,TAIL)]++;
    }
    assert(seen==(1u<<SPECIES)-1 && !counts[0] && counts[1] && counts[2] && counts[3]);
    printf("PASS: blind boxes all species, 1/2/3 traits: %d/%d/%d\n",counts[1],counts[2],counts[3]);
}
static void check_medals(void) {
    Game g;
    game_new(&g,1800000000);
    g.journal.bank=BANK_UNIT*13LL;
    int coins=g.coins;
    assert(!claim_medal(&g,-1) && !claim_medal(&g,MEDAL_COUNT));
    for (int i=0;i<MEDAL_COUNT;i++) {
        assert(!claim_medal(&g,i));
        g.journal.awards|=1u<<i;
        assert(pending_medals(&g.journal)==(1u<<i));
        assert(claim_medal(&g,i)==medal_gold[i]);
        assert(!claim_medal(&g,i) && !pending_medals(&g.journal));
    }
    assert(g.coins==coins+1400 && g.journal.bank==BANK_UNIT*13LL && !g.journal.claimed);
    g.coins=INT_MAX;
    g.journal.awards=1;
    assert(!claim_medal(&g,0) && pending_medals(&g.journal)==1);
    puts("PASS: 8 one-time achievement rewards, locked states, income isolation and overflow");
}
static void check_journal(void) {
    Game g,other;
    game_new(&g,1800000000);
    assert(paths(L"build-host"));
    Snapshot v8={.version=8,.game=g};
    assert(!transfer(&v8.game,2));
    v8.game.pet[0].genes=ACTIVE_GENES|(2<<6)|(3<<15)|(3<<9);
    v8.game.journal.egg=(1<<6)|(2<<15)|5;
    v8.game.hatched[0][FIN]=8;
    v8.game.hatched[0][TAIL]=2;
    v8.game.pet[2].genes=(2<<12)|(2<<9);
    v8.game.journal.book[0].tails=15; // Obsolete data must not unlock tails.
    v8.game.pet[0].cooldown=g.stamp+60*3600;
    v8.game.pet[1].cooldown=g.stamp+48*3600;
    v8.game.pet[2].cooldown=g.stamp+70*3600;
    old_fixture(&v8);
    assert(read_save(primary,&other) && !other.pet[1].cooldown);
    assert(other.pet[0].genes==ACTIVE_GENES && other.journal.egg==5 && other.hatched[0][FIN]==8);
    assert(other.journal.book[0].tails==11 && other.journal.book[2].tails==5);
    assert(other.pet[2].genes==(2<<12) && other.tank.fish[0].growth==55);
    assert(other.pet[0].cooldown==g.stamp+12*3600 && other.pet[2].cooldown==g.stamp+22*3600);
    assert(write_save(&other) && read_save(primary,&other) && other.pet[0].cooldown==g.stamp+12*3600);
    assert(other.journal.book[0].tails==11 && other.journal.book[2].tails==5);
    puts("PASS: legacy growth and cooldown migration, active and stored tails, v16 reload");
    Snapshot v11={.version=11,.game=g};
    v11.game.pet[0].genes=5|(3<<18);
    v11.game.pet[0].trait=3;
    v11.game.tank.fish[0].pace=124;
    v11.game.journal.egg=(2<<18)|(1<<12);
    v11.game.journal.book[0].tails=15;
    old_fixture(&v11);
    assert(read_save(primary,&other));
    assert(other.pet[0].genes==5 && other.pet[0].trait==3 && other.tank.fish[0].pace==110);
    assert(other.journal.egg==(1<<12) && other.journal.book[0].tails==15);
    for (int trait=0;trait<TRAITS;trait++) {
        other.pet[0].trait=trait;
        other.pet[0].genes=0;
        refresh_pet(&other,0);
        int pace=other.tank.fish[0].pace;
        other.pet[0].genes=ACTIVE_GENES;
        refresh_pet(&other,0);
        assert(other.tank.fish[0].pace==pace);
    }
    puts("PASS: v11 personality pace migration and appearance-independent speed for all traits");
    g.stock[2]=12;
    g.meal=2;
    Snapshot v6={.version=6,.game=g};
    v6.game.pet[0].genes=0xdeadbeef; // Unspecified padding in older files.
    old_fixture(&v6);
    assert(read_save(primary,&other) && other.meal==2 && other.stock[2]==12);
    assert(!other.pet[0].genes && other.journal.book[0].colors==1 && !other.journal.book[0].first);
    assert(!transfer(&g,2));
    g.pet[1].health=1;
    refresh_pet(&g,1);
    other=g;
    int rate=income(&g.pet[0]);
    advance(&g,g.stamp+3600);
    assert(g.journal.bank==rate*3600LL);
    advance(&g,g.stamp+DAY-3600);
    for (int i=0;i<96;i++) advance(&other,other.stamp+900);
    assert(g.journal.bank==other.journal.bank && g.journal.bank>BANK_UNIT);
    int before=g.coins,amount=claim(&g);
    assert(amount>0 && g.coins==before+amount && !claim(&g));
    assert(write_save(&g) && read_save(primary,&other) && other.journal.bank==g.journal.bank);
    g.journal.bank=(int64_t)BANK_LIMIT*BANK_UNIT-1;
    advance(&g,g.stamp+60);
    assert(claim(&g)==BANK_LIMIT);
    game_new(&g,1800000000);
    assert(!buy(&g,0));
    g.coins=100;
    g.pet[0].age=g.pet[3].age=10*DAY;
    g.pet[0].xp=g.pet[3].xp=2560;
    g.pet[0].genes=g.pet[3].genes=2|(3<<3)|(3<<12);
    assert(!breed(&g,0,3));
    uint32_t egg=g.journal.egg;
    Snapshot prior={.version=7,.game=g};
    prior.game.pet[0].reserved[0]=17;
    prior.game.journal.book[0].colors|=1u<<6;
    old_fixture(&prior);
    assert(read_save(primary,&other) && other.journal.egg==egg);
    assert(!other.pet[0].reserved[0] && other.parents[0]==g.parents[0]);
    assert((other.hatched[0][BODY]&(1u<<6)) && !other.hatched[1][BODY]);
    assert(write_save(&g) && read_save(primary,&other));
    advance(&other,other.hatch);
    assert(other.pet[4].genes==egg && other.journal.newborn==other.pet[4].uid);
    assert(other.journal.total==1 && other.journal.book[0].born==1);
    assert(other.journal.book[0].colors&(1u<<gene(egg,BODY)));
    assert(write_save(&other) && read_save(primary,&g));
    assert(!memcmp(g.hatched,other.hatched,sizeof g.hatched));
    assert(g.hatched[0][FIN]&(1u<<gene(g.pet[4].genes,FIN)));
    advance(&other,other.stamp+20*DAY);
    assert(other.journal.memories==5 && !other.tank.count);
    while (other.drops) assert(collect_drop(&other,0));
    assert(write_save(&other) && read_save(primary,&g) && species_unlocked(&g,0));
    assert(g.journal.memories==5 && g.journal.past[0].uid==other.journal.past[0].uid);
    game_new(&g,1800000000);
    assert(!buy(&g,0));
    g.pet[0].age=g.pet[3].age=10*DAY;
    g.pet[0].xp=g.pet[3].xp=2560;
    g.coins=5000;
    const int rates[]={100,400,300,600};
    for (int scenario=0;scenario<4;scenario++) {
        Game pair=g;
        if (scenario&1) pair.pet[3].xp=50000;
        if (scenario&2) pair.pet[0].age=pair.pet[3].age=50*DAY;
        if (scenario==3) {
            pair.pet[0].genes=pair.pet[3].genes=ACTIVE_GENES;
            memset(pair.hatched[0],255,2);
        }
        int rate=triple_per_mille(pair.pet,pair.pet+3);
        assert(rate==rates[scenario] && rate==triple_per_mille(pair.pet+3,pair.pet));
        int counts[4]={0};
        for (int i=0;i<10000;i++) {
            other=pair;
            assert(!breed(&other,0,3));
            advance(&other,other.hatch);
            uint32_t dna=other.pet[4].genes;
            int body=!!gene(dna,BODY),fin=!!gene(dna,FIN),tail=!!gene(dna,TAIL);
            counts[body+fin+tail]++;
            assert(scenario==3 || body || fin);
        }
        assert(!counts[0] && abs(counts[2]-3000)<200 && abs(counts[3]-rate*10)<200);
        printf("PASS: triple target %d/1000, 10000 hatches: one=%d two=%d three=%d\n",
               rate,counts[1],counts[2],counts[3]);
    }
    for (int round=0;round<40;round++) {
        other=g;
        assert(!breed(&other,0,3));
        assert(!memcmp(g.hatched,other.hatched,sizeof g.hatched));
        advance(&other,other.hatch);
        bool need=false,fresh=false;
        for (int i=BODY;i<=FIN;i++) {
            unsigned mask=254u;
            unsigned missing=mask&~g.hatched[0][i];
            need|=missing!=0;
            fresh|=(other.hatched[0][i]&missing)!=0;
        }
        if (need) assert(fresh);
        assert(!(other.pet[4].genes&~ACTIVE_GENES));
        assert(other.tank.fish[4].growth==55);
        assert(other.journal.book[0].tails&(1u<<gene(other.pet[4].genes,TAIL)));
        memcpy(g.hatched,other.hatched,sizeof g.hatched);
    }
    for (int i=BODY;i<=FIN;i++) {
        unsigned mask=254u;
        assert((g.hatched[0][i]&mask)==mask && !g.hatched[1][i]);
    }
    for (int i=BODY;i<=FIN;i++) {
        g.hatched[0][i]=254u&~(1u<<5);
        other=g;
        assert(!breed(&other,0,3) && gene(other.journal.egg,i)==5);
        g.hatched[0][i]=254u;
    }
    puts("PASS: 40 hatches, species isolation, last missing body or fin color guaranteed");
    puts("PASS: v6 padding migration, split income, collection cap, saved embryo, permanent discoveries and memories");
}
static void check_fusion(void) {
    Game g;
    game_new(&g,1800000000);
    g.coins=9999;
    assert(!buy(&g,0) && !buy(&g,0));
    const int slots[]={0,3,4};
    g.pet[0].genes=5|(7<<3);
    g.pet[3].genes=1|(2<<3);
    g.pet[4].genes=3<<12;
    assert(fuse_pets(&g,(int[]){0,3,-1}));
    assert(fuse_pets(&g,(int[]){0,3,3}));
    assert(fuse_pets(&g,(int[]){0,3,1}));
    assert(g.coins==9799 && g.tank.count==5);
    g.coins=99;
    assert(fuse_pets(&g,slots) && g.coins==99);
    g.coins=100;
    assert(!fuse_pets(&g,slots) && g.coins==0 && g.tank.count==6);
    assert(g.pet[5].genes==(5|(2<<3)|(3<<12)) && g.pet[5].species==0 && level(g.pet+5)==1);
    assert(g.pet[0].genes==(5|(7<<3)) && g.pet[3].genes==(1|(2<<3)) && g.pet[4].genes==(3<<12));
    Game box=g;
    assert(!transfer(&box,4) && !transfer(&box,3) && !transfer(&box,0));
    assert(box.stored==3 && box.tank.count==3);
    box.coins=100;
    assert(fuse_pets(&box,(int[]){3,4,6}) && box.coins==100);
    Pet donors[3];
    memcpy(donors,box.pet+3,sizeof donors);
    assert(!fuse_pets(&box,(int[]){3,4,5}));
    assert(box.coins==0 && box.stored==3 && box.tank.count==4);
    assert(box.pet[3].genes==(5|(2<<3)|(3<<12)) && !memcmp(donors,box.pet+4,sizeof donors));
    assert(game_valid(&box));
    g.coins=9999;
    while (g.tank.count<TANK_CAPACITY-1) assert(!buy(&g,0));
    g.hatch=g.stamp+100;
    int coins=g.coins;
    assert(fuse_pets(&g,slots) && g.coins==coins);
    g.hatch=0;
    assert(!fuse_pets(&g,slots) && fuse_pets(&g,slots) && g.coins==coins-100);
}
static void check_sale(void) {
    Game g;
    game_new(&g,1800000000);
    assert(!transfer(&g,2));
    uint32_t active=g.pet[0].uid,other=g.pet[1].uid,stored=g.pet[2].uid;
    g.journal.newborn=active;
    int x=g.tank.fish[1].x;
    assert(!sell_pet(&g,active) && g.coins==150 && !g.journal.newborn);
    assert(g.tank.count==1 && g.stored==1 && g.pet[0].uid==other && g.tank.fish[0].x==x);
    assert(sell_pet(&g,active) && g.coins==150 && !g.drops && species_unlocked(&g,0));
    assert(!buy(&g,0) && g.pet[2].uid==stored);
    assert(!sell_pet(&g,stored) && !g.stored && g.coins==100 && g.tank.count==2);
    assert(!sell_pet(&g,other) && !sell_pet(&g,g.pet[0].uid) && !g.tank.count);
    assert(!buy(&g,1) && g.tank.count==1 && g.coins==100);
}
int main(void) {
    check_sale();
    check_fusion();
    Game legacy;
    FILE *fixture=fopen("build-host/legacy-check.dat","rb");
    if (fixture) {
        fclose(fixture);
        assert(read_save(L"build-host/legacy-check.dat",&legacy) && legacy.legacy_grace);
    }
    check_life();
    check_hatch_cooldown();
    assert(paths(L"build-host"));
    check_log_history();
    check_blind_box();
    check_medals();
    check_journal();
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
    assert(advance(&g, start + 2 * DAY) && g.tank.count == 5 && g.pet[4].uid == g.journal.newborn);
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
        old_fixture(&old);
        Game loaded;
        assert(read_save(primary,&loaded));
        assert(loaded.pet[0].xp == 33 && level(loaded.pet+4) == 21);
        Game grace=loaded;
        assert(grace.legacy_grace && advance(&grace,grace.stamp+30*DAY));
        assert(!grace.drops && grace.pet[0].health==1 && !grace.pet[0].slept && !grace.legacy_grace);
        assert(write_save(&loaded) && read_save(primary,&loaded));
        assert(loaded.pet[0].xp == 33 && loaded.pet[4].xp == 12627);
    }
    puts("PASS: v1/v2/v3/v4 XP migration, stored pets and v16 reload");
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
    for (int i = 0; i < OLD_BOX; i++) {
        assert(!buy(&g, i % SPECIES));
        assert(!transfer(&g, 3));
    }
    assert(g.stored == OLD_BOX);
    uint32_t uid = g.pet[0].uid;
    assert(swap_pet(&g, 0, 14) && g.pet[g.tank.count + 14].uid == uid && game_valid(&g));
    while (g.tank.count < OLD_TANK) assert(!buy(&g,0));
    Snapshot v12={.version=12,.game=g};
    old_fixture(&v12);
    Game loaded12;
    assert(read_save(primary,&loaded12) && loaded12.tank.count==13 && loaded12.stored==15);
    assert(!memcmp(g.pet,loaded12.pet,OLD_PETS*sizeof(Pet)));
    assert(loaded12.tank.random==g.tank.random);
    g=loaded12;
    while (g.tank.count < TANK_CAPACITY-1) assert(!buy(&g,0));
    int a=TANK_CAPACITY-3,b=a+1;
    g.pet[a].age=g.pet[b].age=10*DAY;
    g.pet[a].xp=g.pet[b].xp=2560;
    assert(!breed(&g,a,b) && buy(&g,0) && transfer(&g,g.tank.count));
    g.journal.events=OLD_EVENTS;
    memset(g.journal.log+OLD_EVENTS,0,LOG_DELTA);
    v13_fixture(&g);
    Game from13;
    assert(read_save(primary,&from13) && from13.stored==15 && from13.hatch==g.hatch);
    assert(!memcmp(from13.pet,g.pet,45*sizeof(Pet)));
    assert(!memcmp(&from13.stored,&g.stored,sizeof(Game)-offsetof(Game,stored)));
    g=from13;
    assert(write_save(&g) && read_save(primary,&g) && g.hatch);
    advance(&g,g.hatch);
    assert(g.tank.count==30 && g.stored==15 && g.pet[29].uid==g.journal.newborn);
    assert(write_save(&g) && read_save(primary,&g) && g.pet[44].uid==uid);
    assert(swap_pet(&g,29,14) && g.pet[29].uid==uid);
    while (g.stored<BOX) {
        assert(!transfer(&g,1));
        assert(!buy(&g,0));
    }
    assert(g.stored==30 && g.tank.count==30 && transfer(&g,0));
    uint32_t last=g.pet[59].uid;
    assert(write_save(&g) && read_save(primary,&g) && g.stored==30 && g.pet[59].uid==last);
    assert(swap_pet(&g,29,29) && g.pet[29].uid==last && game_valid(&g));
    puts("PASS: v12 and v13 import, 29 + egg, 30 active + 30 stored, reload and swap");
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
    for (int i = 3; i < TANK_CAPACITY; i++)
        assert(!buy(&g, i%SPECIES));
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
    puts("PASS: 2 simulated hours with 30 pets, feeding and periodic render");
    puts("PASS: feeding, purchases, storage, 14/15, offline hatch, backup recovery, 13 "
         "same-species schools");
    return 0;
}
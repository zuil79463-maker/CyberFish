#include "game.h"
#include "render/renderer.h"
#include <stdlib.h>
#include <math.h>
#include <limits.h>
#include <string.h>
static int clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int growth(const Pet *p) {
    int hours = p->age >= 14*DAY ? 336 : (int)(p->age/3600);
    return 55 + 25*hours/336 + 20*(level(p)-1)/(MAX_LEVEL-1);
}
Experience experience(const Pet *p) {
    int n = 1;
    int64_t xp = p->xp, cost = FIRST_XP;
    while (n < MAX_LEVEL && xp >= cost) {
        xp -= cost;
        if (n < FLAT_LEVEL) cost = next_xp_cost(cost);
        n++;
    }
    return (Experience){n, xp, n == MAX_LEVEL ? 0 : cost};
}
int level(const Pet *p) { return experience(p).level; }
static Pet born(Game *g, int species, int trait) {
    return (Pet){.uid = ++g->serial,
                 .species = species,
                 .trait = trait,
                 .health = 100,
                 .full = 80,
                 .mood = 75};
}
void refresh_pet(Game *g, int i) {
    FishInstance *f = &g->tank.fish[i];
    Pet *p = &g->pet[i];
    f->growth = growth(p);
    if (p->health > 1) {
        if (!f->pace) f->remaining=0;
        p->slept = 0;
        f->pace = p->health < 25 ? 55 : (int[]){115, 90, 95, 110, 100}[p->trait];
        return;
    }
    if (!f->pace) return;
    // Keep the actual pose and position. Only the destination changes.
    f->tx=f->x/UNIT;
    f->ty=TANK_H-f->margin_y-24;
    f->pace=f->vx=f->vy=f->pitch_rate=f->thrust=0;
    f->remaining=1000;
    f->activity=REST;
}
static void sync_tank(Game *g, int n) {
    if (!n) {
        g->tank.count=0;
        return;
    }
    Aquarium old = g->tank;
    int types[SPECIES];
    for (int i = 0; i < n; i++)
        types[i] = g->pet[i].species;
    aquarium_stock(&g->tank, old.random ? old.random : 1234, types, n);
    if (old.count)
        g->tank.camera = old.camera;
    for (int i = 0; i < n; i++) {
        FishInstance *f = g->tank.fish + i;
        Pet *p = g->pet + i;
        for (int j = 0; j < old.count; j++)
            if (old.fish[j].uid == p->uid)
                *f = old.fish[j];
        f->uid = p->uid;
        refresh_pet(g,i);
    }
}
void game_new(Game *g, int64_t now) {
    *g = (Game){.coins = 100, .stamp = now, .day = (now + 28800) / DAY};
    for (int i = 0; i < STARTERS; i++)
        g->pet[i] = born(g, i, i == 2 ? 3 : i);
    sync_tank(g, STARTERS);
}
bool game_valid(const Game *g) {
    int n = g->tank.count;
    if (n < 0 || n > SPECIES || g->drops < 0 || g->drops > MAX_DROPS-n-!!g->hatch || g->stored < 0 || g->stored > BOX || g->coins < 0 || g->stamp <= 0 ||
        (unsigned)g->meal>=3 || g->stock[0]<0 || g->stock[1]<0 || g->stock[2]<0 || !g->tank.random ||
        (g->hatch && (n >= SPECIES || (unsigned)g->embryo >= SPECIES || (unsigned)g->trait >= 5)))
        return false;
    for (int k=0;k<g->drops;k++) {
        const Drop *d=&g->drop[k];
        if ((unsigned)d->pet.species>=SPECIES || (unsigned)d->pet.trait>=5 ||
            d->pet.name[16] || (unsigned)d->x>=TANK_W || (unsigned)d->y>=TANK_H)
            return false;
    }
    for (int i = 0; i < n + g->stored; i++) {
        const Pet *p = g->pet + i;
        if (!p->uid || p->uid > g->serial || (unsigned)p->species >= SPECIES ||
            (unsigned)p->trait >= 5 || p->name[16] || p->age < 0 || p->health < 1 ||
            p->health > 100 || (unsigned)p->slept > SLEEP_LIMIT || (unsigned)p->full > 100 || p->xp < 0)
            return false;
        if (i < n && (p->uid != g->tank.fish[i].uid || p->species != g->tank.fish[i].species))
            return false;
        for (int j = 0; j < i; j++)
            if (g->pet[j].uid == p->uid)
                return false;
    }
    return true;
}
static void add(Game *g, Pet p) {
    int n = g->tank.count;
    memmove(g->pet + n + 1, g->pet + n, g->stored * sizeof(Pet));
    g->pet[n] = p;
    sync_tank(g, n + 1);
}
// Both active and stored pets count, regardless of how they joined the tank.
bool species_unlocked(const Game *g, int species) {
    for (int i = 0; i < g->tank.count + g->stored; ++i)
        if (g->pet[i].species == species)
            return true;
    return false;
}
const char *buy(Game *g, int species) {
    if ((unsigned)species >= SPECIES)
        return "品种无效";
    if (g->tank.count + !!g->hatch >= SPECIES)
        return "鱼缸已满或有预留位置";
    if (g->drops + g->tank.count + !!g->hatch >= MAX_DROPS)
        return "请先拾取肉块";
    if (g->coins < PRICE)
        return "金币不足";
    g->coins -= PRICE;
    add(g, born(g, species, rand() % 5));
    return NULL;
}
bool swap_pet(Game *g, int active, int stored) {
    if (active < 0 || active >= g->tank.count || stored < 0 || stored >= g->stored)
        return false;
    if (g->pet[active].health==1) return false;
    Pet *box = g->pet + g->tank.count + stored, tmp = *box;
    *box = g->pet[active];
    g->pet[active] = tmp;
    sync_tank(g, g->tank.count);
    return true;
}
const char *transfer(Game *g, int index) {
    int n = g->tank.count;
    if (index < 0 || index >= n + g->stored)
        return "选择无效";
    Pet p = g->pet[index];
    int destination = index < n ? n - 1 : n;
    if (index < n) {
        if (p.health==1) return "休眠中，请先用健康鱼饵唤醒";
        if (n == 1 || g->stored == BOX)
            return "需留一只宠物，且收纳箱有空位";
        g->pet[index] = g->pet[--n];
        g->stored++;
    } else {
        if (n + g->drops + !!g->hatch >= MAX_DROPS) return "请先拾取肉块";
        if (n + !!g->hatch >= SPECIES)
            return "鱼缸已满";
        g->pet[index] = g->pet[n++];
        g->stored--;
    }
    g->pet[destination] = p;
    sync_tank(g, n);
    return NULL;
}
BreedRule breed_rule(const Pet *a, const Pet *b) {
    int x=level(a),y=level(b),high=x>y?x:y;
    return high>=26 ? (BreedRule){20,18} : high>=21 ? (BreedRule){30,12} : (BreedRule){50,6};
}
const char *breeding_error(const Game *g, int a, int b) {
    if (a < 0 || b < 0 || a >= g->tank.count || b >= g->tank.count || a == b)
        return "不能重复选同一只";
    if (g->hatch)
        return "正在孵化";
    if (g->tank.count+g->drops >= MAX_DROPS) return "请先拾取肉块";
    if (g->tank.count >= SPECIES)
        return "请先腾出一个位置";
    const Pet *x = g->pet + a, *y = g->pet + b;
    if (x->species != y->species)
        return "必须是相同品种";
    if (level(x) < BREED_LEVEL || level(y) < BREED_LEVEL)
        return "双方至少 15 级";
    if (x->age < BREED_AGE * DAY || y->age < BREED_AGE * DAY)
        return "双方需满 10 天";
    if (x->health < 70 || y->health < 70)
        return "健康至少 70";
    if (x->cooldown > g->stamp || y->cooldown > g->stamp)
        return "亲代冷却中";
    for (int j = 0; j < 2; j++) {
        uint32_t u = x->parents[j];
        if (u == y->uid || y->parents[j] == x->uid ||
            (u && (u == y->parents[0] || u == y->parents[1])))
            return "亲子或有共同亲代";
    }
    if (g->coins < breed_rule(x,y).fee)
        return "金币不足";
    return NULL;
}
const char *breed(Game *g, int a, int b) {
    const char *error = breeding_error(g, a, b);
    if (error)
        return error;
    Pet *x = g->pet + a, *y = g->pet + b;
    BreedRule rule=breed_rule(x,y);
    g->coins -= rule.fee;
    g->parents[0] = x->uid;
    g->parents[1] = y->uid;
    x->cooldown = y->cooldown = g->stamp + 3 * DAY;
    g->incubation=rule.hours*3600;
    g->hatch = g->stamp + g->incubation;
    g->embryo = x->species;
    g->trait = rand() % 4 ? (rand() % 2 ? x : y)->trait : rand() % 5;
    return NULL;
}
int upgrade_price(const Pet *p) {
    Experience xp=experience(p);
    // Ten times the price of 10 servings x 5 grains x 5 XP per coin.
    return (int)((xp.required ? xp.required-xp.earned+24 : 0)/25);
}
const char *upgrade(Game *g,int i) {
    if ((unsigned)i>=(unsigned)g->tank.count) return "请选择在缸宠物";
    Pet *p=&g->pet[i];
    int fee=upgrade_price(p);
    if (!fee) return "已经满级";
    if (p->health==1) return "请先唤醒宠物";
    if (g->coins<fee) return "金币不足";
    Experience xp=experience(p);
    g->coins-=fee;
    p->xp+=xp.required-xp.earned;
    refresh_pet(g,i);
    return NULL;
}
bool revive(Game *g,int i) {
    if ((unsigned)i>=(unsigned)g->tank.count || g->pet[i].health!=1 || !g->stock[2]) return false;
    Pet *p=&g->pet[i];
    g->stock[2]--;
    if (g->meal==2 && !g->stock[2] && g->stock[0]) g->meal=0;
    p->health+=15;
    p->full=clamp(p->full+15,0,100);
    if (level(p)<MAX_LEVEL) p->xp+=5;
    refresh_pet(g,i);
    return true;
}
bool collect_drop(Game *g,int index) {
    if ((unsigned)index>=(unsigned)g->drops || g->stock[2]==INT_MAX) return false;
    g->stock[2]++;
    g->drops--;
    memmove(g->drop+index,g->drop+index+1,(g->drops-index)*sizeof(Drop));
    return true;
}
static void leave_drop(Game *g,const Pet *p,int x) {
    // Prefer a free patch of floor below the resting place. Once all
    // columns are occupied, use the shortest stack and collect top first.
    int stacks[23]={0}, best=0, score=INT_MAX;
    for (int i=0;i<g->drops;i++) stacks[clamp((g->drop[i].x-40)/40,0,22)]++;
    for (int i=0;i<23;i++) {
        int distance=abs(x-(40+i*40))+TANK_W*stacks[i];
        if (distance<score) { score=distance; best=i; }
    }
    g->drop[g->drops++]=(Drop){*p,40+40*best,TANK_H-26};
}
static bool age_pets(Game *g, int start, int64_t dt) {
    bool changed=false;
    for (int i=start;i<g->tank.count;) {
        Pet *p=&g->pet[i];
        int64_t end=p->age+dt;
        // Only iterate hourly boundaries until sleep. Even a years-long gap
        // then requires at most 84 iterations for a healthy, fully fed pet.
        while (p->health>1 && p->age/3600 < end/3600) {
            p->age=(p->age/3600+1)*3600;
            p->full=clamp(p->full-3,0,100);
            p->health=clamp(p->health+(p->full>60 ? 1 : p->full ? 0 : -2),1,100);
            p->mood=clamp(p->mood+(p->full>=30 ? 1 : -2),0,100);
            if (p->health==1) changed=true;
        }
        if (p->health==1) {
            int64_t asleep=g->legacy_grace ? 0 : p->slept+end-p->age;
            refresh_pet(g,i);
            if (asleep>SLEEP_LIMIT) {
                FishInstance *f=&g->tank.fish[i];
                p->age=end-(asleep-SLEEP_LIMIT);
                p->slept=SLEEP_LIMIT;
                leave_drop(g,p,f->x/UNIT);
                int left=--g->tank.count-i;
                memmove(p,p+1,(left+g->stored)*sizeof *p);
                memmove(f,f+1,left*sizeof *f);
                changed=true;
                continue;
            }
            p->slept=(int)asleep;
        }
        p->age=end;
        refresh_pet(g,i++);
    }
    return changed;
}
bool advance(Game *g, int64_t now) {
    if (now <= g->stamp)
        return false;
    bool changed = false;
    int64_t day = (now + 28800) / DAY;
    if (day > g->day) {
        g->day = day;
        g->coins += 20;
        g->meals = 0;
        changed = true;
    }
    changed |= age_pets(g, 0, now - g->stamp);
    if (g->hatch && g->hatch <= now) {
        Pet baby = born(g, g->embryo, g->trait);
        memcpy(baby.parents, g->parents, sizeof baby.parents);
        add(g, baby);
        age_pets(g, g->tank.count - 1, now - g->hatch);
        g->hatch = 0;
        g->coins += 15;
        changed = true;
    }
    g->legacy_grace=0;
    g->stamp = now;
    return changed;
}
bool feed(Game *g, Food *all, int x, int y, int type) {
    Serving *food = NULL;
    for (int k = 0; k < FOOD_BATCHES; k++)
        if (!all->batch[k].active) {
            food = all->batch + k;
            break;
        }
    if (!food || all->cooldown || type < 0 || type > 2 || g->stock[type] <= 0)
        return false;
    g->stock[type]--;
    all->cooldown = 3000;
    *food = (Serving){.active = true, .type = type};
    // Scatter from one spot. Alternate sides so each handful spreads out.
    int side = rand() % 2 ? 1 : -1;
    for (int j = 0; j < GRAINS; j++) {
        Grain *z = food->grain + j;
        z->x = z->origin_x = clamp(x + rand()%7 - 3, 4, TANK_W - 4);
        z->y = z->origin_y = clamp(y + rand()%7 - 3, 4, TANK_H - 4);
        z->delay = j ? j * 48 + rand()%35 : 0;
        z->live = true;
        z->radius = 3 + rand()%3;
        z->vx = side * (j == 4 ? rand()%24 : 28 + (j/2)*60 + rand()%45);
        side = -side;
        z->vy = rand()%105 - 70;
        z->sink = 6 + rand()%8 + (z->radius-3)*2;
        z->phase = (rand()%628)*0.01f;
    }
    return true;
}
// Analytic linear drag: the initial impulse decays, gravity and buoyancy
// settle into terminal speed. Sampling by age keeps trajectories frame independent.
static void drift(Grain *z, int age) {
    float t = (age - z->delay) * .001f;
    float impulse = (1.f - expf(-2.5f*t)) / 2.5f;
    float current = 5.f * (sinf(t*1.3f + z->phase) - sinf(z->phase));
    float x = z->origin_x + z->vx*impulse + current;
    float y = z->origin_y + z->sink*t + (z->vy-z->sink)*impulse;
    if (x < 4) x = 4 + (4-x)*.4f;
    if (x > TANK_W-4) x = TANK_W-4 - (x-TANK_W+4)*.4f;
    z->x = (int)lroundf(x);
    z->y = clamp((int)lroundf(y),4,TANK_H-4);
    if (z->y==TANK_H-4) z->expires_ms=age+FLOOR_MS;
}
static bool eat(Game *g, Serving *food, Pet *p) {
    int before = level(p);
    if (before < MAX_LEVEL)
        p->xp += food->type == 1 ? 10 : 5;
    bool leveled = level(p) > before;
    if (leveled)
        g->coins += LEVEL_REWARD;
    p->bond = clamp(p->bond + 2, 0, 100);
    p->full = clamp(p->full + (int[]){15, 20, 15}[food->type], 0, 100);
    p->health = clamp(p->health + (food->type == 2 ? 15 : 0), 1, 100);
    p->mood = clamp(p->mood + 5, 0, 100);
    if (!food->rewarded && g->meals < 10) {
        g->meals++;
        g->coins += 2;
    }
    food->rewarded = true;
    return leveled;
}
bool swim(Game *g, Food *all, int ms, MotionInput motion) {
    Aquarium *a = &g->tank;
    bool changed = false;
    all->cooldown = clamp(all->cooldown - ms, 0, 3000);
    bool busy[SPECIES] = {0};
    int mouth_x[SPECIES],mouth_y[SPECIES];
    bool mouths_ready=false;
    memset(all->jaw,0,sizeof all->jaw);
    memset(all->leveled,0,sizeof all->leveled);
    // Reserve ongoing bites before assigning new targets. Pet indices can change
    // on storage or exchange, so a bite belongs to a persistent pet ID.
    for (int k=0;k<FOOD_BATCHES;k++) {
        Serving *food=&all->batch[k];
        if (!food->active) continue;
        for (int j=0;j<GRAINS;j++) {
            Grain *z=&food->grain[j];
            if (!z->live || !z->eater) continue;
            int i=0;
            while (i<a->count && g->pet[i].uid!=z->eater) i++;
            if (i==a->count || g->pet[i].health==1) {
                z->eater=0;
                z->bite_ms=0;
                z->x=z->start_x;
                z->y=z->start_y;
                continue;
            }
            busy[i]=true;
            FishInstance *f=&a->fish[i];
            f->activity=REST;
            f->remaining=350;
            z->bite_ms+=ms;
            if (z->bite_ms>=BITE_MS) {
                all->leveled[i]=eat(g,food,&g->pet[i]);
                refresh_pet(g,i);
                changed=true;
                z->live=false;
                continue;
            }
            int open=sine_mdeg(z->bite_ms*180000/BITE_MS)/64;
            all->jaw[i]=open;
            int mx,my;
            mouth_position(f,open,&mx,&my);
            float t=(float)z->bite_ms/BITE_MS;
            float pull=t*t*(3.f-2.f*t);
            z->x=z->start_x+(int)lroundf((mx-z->start_x)*pull);
            z->y=z->start_y+(int)lroundf((my-z->start_y)*pull);
        }
    }
    for (int k = 0; k < FOOD_BATCHES; k++) {
        Serving *food = all->batch + k;
        if (!food->active) continue;
        food->age_ms+=ms;
        food->active=false;
        for (int j = 0; j < GRAINS; j++) {
            Grain *z = food->grain + j;
            if (!z->live) continue;
            if (z->eater || food->age_ms<z->delay) {
                food->active=true;
                continue;
            }
            if (!z->expires_ms) drift(z,food->age_ms);
            if (z->expires_ms && food->age_ms>=z->expires_ms) {
                z->live=false;
                continue;
            }
            food->active=true;
            if (!mouths_ready) {
                for (int i=0;i<a->count;i++)
                    mouth_position(&a->fish[i],0,&mouth_x[i],&mouth_y[i]);
                mouths_ready=true;
            }
            int best=INT_MAX, idx=-1;
            for (int i=0;i<a->count;i++) {
                FishInstance *f=a->fish+i;
                if (busy[i] || !f->pace || g->pet[i].full>=95 || (f->species==5 && z->y<420)) continue;
                int dx=f->x/UNIT-z->x,dy=f->y/UNIT-z->y;
                int d=dx*dx+dy*dy;
                if (d>300*300) continue;
                // Let a fish already within bite range eat first, even
                // when a neighbour's body centre is closer to the grain.
                int u=mouth_x[i]-z->x,v=mouth_y[i]-z->y;
                int reach=16+f->scale/12;
                int cost=d+g->pet[i].full*60;
                if (u*u+v*v<=reach*reach) cost-=100000;
                if (cost<best) {
                    best=cost;
                    idx=i;
                }
            }
            if (idx<0) continue;
            FishInstance *f=a->fish+idx;
            busy[idx]=true;
            int mx=mouth_x[idx],my=mouth_y[idx];
            int dx=mx-z->x,dy=my-z->y;
            // The body cannot cross the tank margins. Allow suction toward
            // the bottom when the fish is directly above a settled pellet.
            int reach=16+f->scale/12;
            bool bottom=z->expires_ms && abs(dx)<=reach && f->y/UNIT>=TANK_H-f->margin_y-10;
            if (bottom || dx*dx+dy*dy<=reach*reach) {
                z->eater=g->pet[idx].uid;
                z->start_x=z->x;
                z->start_y=z->y;
                f->activity=REST;
                f->remaining=350;
            } else {
                // Aim the mouth, particularly for upright seahorses. Let a
                // sinking grain lead the vertical target by half a second.
                int lead=z->expires_ms?0:(int)lroundf(z->sink*.5f);
                f->tx=z->x;
                f->ty=clamp(z->y+lead+f->y/UNIT-my,0,TANK_H);
                f->activity=FORAGE;
                f->remaining=500;
            }
        }
    }
    aquarium_step(a, ms, motion);
    return changed;
}

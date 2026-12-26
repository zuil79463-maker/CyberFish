#include "game.h"
#include "render/renderer.h"
#include <stdlib.h>
#include <string.h>
static int clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int growth(const Pet *p) {
    int hours = (int)(p->age / 3600);
    return hours >= 336   ? 100
           : hours >= 168 ? 80 + (hours - 168) * 15 / 168
           : hours >= 72  ? 65 + (hours - 72) * 15 / 96
                          : 55 + hours * 10 / 72;
}
int level(const Pet *p) {
    int n = 1, xp = p->xp;
    while (n < 30 && xp >= 15 + 5 * n) {
        xp -= 15 + 5 * n;
        n++;
    }
    return n;
}
static Pet born(Game *g, int species, int trait) {
    return (Pet){.uid = ++g->serial,
                 .species = species,
                 .trait = trait,
                 .health = 100,
                 .full = 80,
                 .mood = 75};
}
static void sync_tank(Game *g, int n) {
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
        f->growth = growth(p);
        f->pace = p->health < 25 ? 55 : (int[]){115, 90, 95, 110, 100}[p->trait];
    }
}
void game_new(Game *g, int64_t now) {
    *g = (Game){.coins = 100, .stamp = now, .day = (now + 28800) / DAY};
    for (int i = 0; i < 3; i++)
        g->pet[i] = born(g, i, i == 2 ? 3 : i);
    sync_tank(g, 3);
}
bool game_valid(const Game *g) {
    int n = g->tank.count;
    if (n < 1 || n > SPECIES || g->stored < 0 || g->stored > BOX || g->coins < 0 || g->stamp <= 0 ||
        !g->tank.random ||
        (g->hatch && (n >= SPECIES || (unsigned)g->embryo >= SPECIES || (unsigned)g->trait >= 5)))
        return false;
    for (int i = 0; i < n + g->stored; i++) {
        const Pet *p = g->pet + i;
        if (!p->uid || p->uid > g->serial || (unsigned)p->species >= SPECIES ||
            (unsigned)p->trait >= 5 || p->name[16] || p->age < 0 || p->health < 1 ||
            p->health > 100 || (unsigned)p->full > 100 || p->xp < 0)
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
const char *buy(Game *g, int species) {
    if ((unsigned)species >= SPECIES)
        return "品种无效";
    if (g->tank.count + !!g->hatch >= SPECIES)
        return "鱼缸已满或有预留位置";
    if (g->coins < PRICE)
        return "金币不足";
    g->coins -= PRICE;
    add(g, born(g, species, rand() % 5));
    return NULL;
}
bool swap_pet(Game *g, int active, int stored) {
    if (active < 0 || active >= g->tank.count || stored < 0 || stored >= g->stored)
        return false;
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
        if (n == 1 || g->stored == BOX)
            return "需留一只宠物，且收纳箱有空位";
        g->pet[index] = g->pet[--n];
        g->stored++;
    } else {
        if (n + !!g->hatch >= SPECIES)
            return "鱼缸已满";
        g->pet[index] = g->pet[n++];
        g->stored--;
    }
    g->pet[destination] = p;
    sync_tank(g, n);
    return NULL;
}
const char *breed(Game *g, int a, int b) {
    if (a < 0 || b < 0 || a >= g->tank.count || b >= g->tank.count || a == b)
        return "请选择两只不同的宠物";
    if (g->hatch)
        return "正在孵化";
    if (g->tank.count >= SPECIES)
        return "请先腾出一个位置";
    Pet *x = g->pet + a, *y = g->pet + b;
    if (x->species != y->species)
        return "必须是相同品种";
    if (level(x) <= 20 || level(y) <= 20)
        return "双方均需达到 21 级";
    if (x->age < 14 * DAY || y->age < 14 * DAY)
        return "双方均需满 14 天";
    if (x->health < 70 || y->health < 70 || x->full < 60 || y->full < 60)
        return "健康至少 70，饱食至少 60";
    if (x->cooldown > g->stamp || y->cooldown > g->stamp)
        return "亲代冷却中";
    for (int j = 0; j < 2; j++) {
        uint32_t u = x->parents[j];
        if (u == y->uid || y->parents[j] == x->uid ||
            (u && (u == y->parents[0] || u == y->parents[1])))
            return "亲子或共同亲代不能配对";
    }
    if (g->coins < 50)
        return "需要 50 金币";
    g->coins -= 50;
    g->parents[0] = x->uid;
    g->parents[1] = y->uid;
    x->cooldown = y->cooldown = g->stamp + 3 * DAY;
    g->hatch = g->stamp + DAY;
    g->embryo = x->species;
    g->trait = rand() % 4 ? (rand() % 2 ? x : y)->trait : rand() % 5;
    return NULL;
}
static void age_pets(Game *g, int start, int64_t dt) {
    for (int i = start; i < g->tank.count; i++) {
        Pet *p = g->pet + i;
        int64_t h = p->age / 3600;
        p->age += dt;
        for (int j = 0; j < 72 && j < p->age / 3600 - h; j++) {
            p->full = clamp(p->full - 3, 0, 100);
            p->health = clamp(p->health + (p->full > 60 ? 1 : p->full ? 0 : -2), 1, 100);
            p->mood = clamp(p->mood + (p->full >= 30 ? 1 : -2), 0, 100);
        }
        g->tank.fish[i].growth = growth(p);
        g->tank.fish[i].pace = p->health < 25 ? 55 : (int[]){115, 90, 95, 110, 100}[p->trait];
    }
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
    age_pets(g, 0, now - g->stamp);
    if (g->hatch && g->hatch <= now) {
        Pet baby = born(g, g->embryo, g->trait);
        memcpy(baby.parents, g->parents, sizeof baby.parents);
        add(g, baby);
        age_pets(g, g->tank.count - 1, now - g->hatch);
        g->hatch = 0;
        g->coins += 15;
        changed = true;
    }
    g->stamp = now;
    return changed;
}
bool feed(Game *g, Food *all, int x, int y, int type) {
    Serving *food = NULL;
    for (int k = 0; k < 5; k++)
        if (!all->batch[k].left) {
            food = all->batch + k;
            break;
        }
    if (!food || all->cooldown || type < 0 || type > 2 || (type && !g->stock[type]))
        return false;
    if (type)
        g->stock[type]--;
    all->cooldown = 3000;
    *food = (Serving){.left = 15000, .type = type};
    for (int j = 0; j < GRAINS; j++)
        food->grain[j] =
            (Grain){.x = clamp(x + 12 * (j - 2), 20, TANK_W - 20), .y = y, .live = true};
    return true;
}
static void eat(Game *g, Serving *food, Pet *p) {
    int before = level(p);
    p->xp += food->type == 1 ? 10 : 5;
    if (level(p) > before)
        g->coins += 5;
    p->bond = clamp(p->bond + 2, 0, 100);
    p->full = clamp(p->full + (int[]){15, 20, 10}[food->type], 0, 100);
    p->health = clamp(p->health + (food->type == 2 ? 15 : 0), 1, 100);
    p->mood = clamp(p->mood + 5, 0, 100);
    if (!food->rewarded && g->meals < 10) {
        g->meals++;
        g->coins += 2;
    }
    food->rewarded = true;
}
bool swim(Game *g, Food *all, int ms, MotionInput motion) {
    Aquarium *a = &g->tank;
    bool changed = false;
    all->cooldown = clamp(all->cooldown - ms, 0, 3000);
    bool busy[SPECIES] = {0};
    for (int k = 0; k < 5; k++) {
        Serving *food = all->batch + k;
        if (!food->left)
            continue;
        int prev = food->left;
        food->left = clamp(prev - ms, 0, 15000);
        int live = 0;
        for (int j = 0; j < GRAINS; j++) {
            Grain *z = food->grain + j;
            if (!z->live)
                continue;
            if (!food->left) {
                z->live = false;
                continue;
            }
            z->y = clamp(z->y + prev / 100 - food->left / 100, 30, TANK_H - 45);
            int best = 999999, idx = -1;
            for (int i = 0; i < a->count; i++) {
                FishInstance *f = a->fish + i;
                if (busy[i] || g->pet[i].full >= 95 || (f->species == 5 && z->y < 420))
                    continue;
                int dx = f->x / UNIT - z->x, dy = f->y / UNIT - z->y;
                int d = dx * dx + dy * dy;
                if (d > 300 * 300)
                    continue;
                int cost = d + g->pet[i].full * 60;
                if (cost < best) {
                    best = cost;
                    idx = i;
                }
            }
            if (idx >= 0) {
                FishInstance *f = a->fish + idx;
                busy[idx] = true;
                int dx = f->x / UNIT - z->x, dy = f->y / UNIT - z->y;
                if (dx * dx + dy * dy <= (f->margin_x + 8) * (f->margin_x + 8)) {
                    eat(g, food, g->pet + idx);
                    z->live = false;
                    changed = true;
                    continue;
                }
                f->tx = z->x;
                f->ty = z->y;
                f->activity = BURST;
                f->remaining = 500;
            }
            live++;
        }
        if (!live)
            food->left = 0;
    }
    aquarium_step(a, ms, motion);
    return changed;
}
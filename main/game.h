#pragma once
#include "aquarium.h"
enum { STARTERS = 3, BOX = 15, PETS = SPECIES + BOX, PRICE = 100, DAY = 86400, GRAINS = 5 };
typedef struct {
    uint32_t uid, parents[2];
    int species, trait, full, health, mood, bond;
    int64_t xp;
    int64_t age, cooldown;
    uint16_t name[17];
    int slept; // Seconds at health 1. Fits in the tail padding of the Windows v4 record.
} Pet;
enum { SLEEP_LIMIT = 36*3600, MAX_DROPS = 256, BREED_AGE = 10 };
typedef struct {
    Pet pet;
    int x, y;
} Drop;
typedef struct { int fee, hours; } BreedRule;
typedef struct {
    Aquarium tank;
    Pet pet[PETS];
    int stored, coins, stock[3], meals;
    uint32_t serial, parents[2];
    int64_t stamp, day, hatch;
    int embryo, trait;
    // Save versions 2-4 end immediately before this field.
    int incubation, drops, legacy_grace;
    Drop drop[MAX_DROPS];
    int meal; // Equipped bait, appended in v6.
} Game;
// The slowest 6 px/s pellet needs under 120 s including drag and floor time.
enum { FOOD_BATCHES = 40, FLOOR_MS = 5000, BITE_MS = 600 };
typedef struct {
    uint32_t eater;
    int bite_ms, start_x, start_y, expires_ms;
    int x, y, origin_x, origin_y, delay, radius;
    float vx, vy, sink, phase;
    bool live;
} Grain;
typedef struct {
    Grain grain[GRAINS];
    int type, age_ms;
    bool active;
    bool rewarded;
} Serving;
typedef struct {
    Serving batch[FOOD_BATCHES];
    int jaw[SPECIES];
    bool leveled[SPECIES]; // Events from the last simulation step only.
    int cooldown;
} Food;
bool swap_pet(Game *g, int active, int stored);
void game_new(Game *g, int64_t now);
bool game_valid(const Game *g);
enum { FIRST_XP = 20, MAX_LEVEL = 30, BREED_LEVEL = 15, LEVEL_REWARD = 5, FLAT_LEVEL = 20 };
typedef struct {
    int level;
    int64_t earned, required;
} Experience;
// Round each step to the nearest integer, with halves rounded upward.
static inline int64_t next_xp_cost(int64_t cost) { return (13 * cost + 5) / 10; }
Experience experience(const Pet *p);
int level(const Pet *p);
BreedRule breed_rule(const Pet *a, const Pet *b);
int upgrade_price(const Pet *p);
const char *upgrade(Game *g, int i);
bool revive(Game *g, int index);
bool collect_drop(Game *g, int index);
void refresh_pet(Game *g, int i);
bool advance(Game *g, int64_t now);
bool species_unlocked(const Game *g, int species);
const char *buy(Game *g, int species);
const char *transfer(Game *g, int index);
const char *breeding_error(const Game *g, int a, int b);
const char *breed(Game *g, int a, int b);
bool feed(Game *g, Food *food, int x, int y, int type);
bool swim(Game *g, Food *food, int ms, MotionInput motion);

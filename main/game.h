#pragma once
#include "aquarium.h"
enum { STARTERS = 3, BOX = 30, PETS = TANK_CAPACITY + BOX, PRICE = 100, SALE_PRICE = 50, DAY = 86400, GRAINS = 5 };
typedef struct {
    uint32_t uid, reserved[2]; // Preserve the binary layout of existing pet records.
    int species, trait, full, health, mood, bond;
    uint32_t genes; // Reserved alignment space in Windows saves through v6.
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
enum { TRAITS=8, HISTORY=128, EVENTS=128, BANK_UNIT=100*DAY, BANK_LIMIT=500 };
// Keep the existing three-bit slots in saved pets and embryos.
enum { BODY=0, FIN=1, TAIL=4 };
enum { COLOR_MASK=63, ACTIVE_GENES=COLOR_MASK|(3<<12) };
static inline unsigned gene(uint32_t dna,int locus) { return (dna>>(3*locus))&7; }
typedef struct {
    int64_t first, oldest;
    unsigned colors, tails, fins;
    int best, largest, born;
} Discovery;
enum { ARRIVAL, HATCHED, ASLEEP, LOST, WOKEN, COLLECTED, AWAY };
typedef struct { int64_t time; int kind, value, species; } Event;
typedef struct {
    int64_t bank;
    Discovery book[SPECIES];
    uint32_t egg, newborn, awards; // Bits 0..7 unlocked, 8..15 paid (previously zero).
    int memories, events, total, claimed;
    Pet past[HISTORY];
    Event log[EVENTS];
} Journal;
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
    Journal journal;
    uint8_t hatched[SPECIES][8]; // Body and fin masks, six reserved bytes for v8 compatibility.
    Pet box_prize; // v16: a paid draw awaiting the player decision, uid 0 when empty.
} Game;
void record_hatch(Game *g,const Pet *p);
void record_pet(Game *g,const Pet *p,int64_t when);
void remember(Game *g,const Pet *p);
int claim(Game *g);
enum { MEDAL_COUNT=8 };
extern const int medal_gold[MEDAL_COUNT];
static inline unsigned pending_medals(const Journal *j) {
    return j->awards & ~(j->awards>>MEDAL_COUNT) & ((1u<<MEDAL_COUNT)-1);
}
int claim_medal(Game *g,int index);
int income(const Pet *p);
void log_event(Game *g,int64_t at,int kind,int value,int species);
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
    int pointer_x, pointer_y, gesture, attention;
    int jaw[TANK_CAPACITY];
    bool leveled[TANK_CAPACITY]; // Events from the last simulation step only.
    int cooldown;
} Food;
int sale_index(const Game *g,uint32_t uid);
const char *sell_pet(Game *g,uint32_t uid);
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
int triple_per_mille(const Pet *a,const Pet *b);
BreedRule breed_rule(const Pet *a, const Pet *b);
int upgrade_price(const Pet *p);
const char *upgrade(Game *g, int i);
bool revive(Game *g, int index);
bool collect_drop(Game *g, int index);
void refresh_pet(Game *g, int i);
bool advance(Game *g, int64_t now);
bool species_unlocked(const Game *g, int species);
enum { FUSION_COST=100 };
const char *fusion_error(const Game *g,const int slots[3]);
uint32_t fusion_genes(const Game *g,const int slots[3]);
const char *fuse_pets(Game *g,const int slots[3]);
enum { BLIND_BOX_PRICE=50 };
const char *buy_blind_box(Game *g);
const char *resolve_box(Game *g,bool keep);
const char *buy(Game *g, int species);
const char *transfer(Game *g, int index);
const char *breeding_error(const Game *g, int a, int b);
const char *breed(Game *g, int a, int b);
bool feed(Game *g, Food *food, int x, int y, int type);
bool swim(Game *g, Food *food, int ms, MotionInput motion);

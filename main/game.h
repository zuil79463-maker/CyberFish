#pragma once
#include "aquarium.h"
enum { BOX = 15, PETS = SPECIES + BOX, PRICE = 100, DAY = 86400, GRAINS = 5 };
typedef struct {
    uint32_t uid, parents[2];
    int species, trait, xp, full, health, mood, bond;
    int64_t age, cooldown;
    uint16_t name[17];
} Pet;
typedef struct {
    Aquarium tank;
    Pet pet[PETS];
    int stored, coins, stock[3], meals;
    uint32_t serial, parents[2];
    int64_t stamp, day, hatch;
    int embryo, trait;
} Game;
typedef struct {
    int x, y;
    bool live;
} Grain;
typedef struct {
    Grain grain[GRAINS];
    int type, left;
    bool rewarded;
} Serving;
typedef struct {
    Serving batch[5];
    int cooldown;
} Food;
bool swap_pet(Game *g, int active, int stored);
void game_new(Game *g, int64_t now);
bool game_valid(const Game *g);
int level(const Pet *p);
bool advance(Game *g, int64_t now);
const char *buy(Game *g, int species);
const char *transfer(Game *g, int index);
const char *breed(Game *g, int a, int b);
bool feed(Game *g, Food *food, int x, int y, int type);
bool swim(Game *g, Food *food, int ms, MotionInput motion);

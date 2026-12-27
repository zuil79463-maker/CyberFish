#pragma once
#include "fish/model.h"
#include <stdbool.h>

#ifdef ESP_PLATFORM
enum { TANK_CAPACITY=SPECIES };
#else
enum { TANK_CAPACITY=30 };
#endif
enum { TANK_W = 960, TANK_H = 640, UNIT = 256 };
typedef struct {
    int x, y;
    bool valid;
} MotionInput; // millidegrees
typedef struct {
    int x, y, vx, vy;
} Camera;
typedef enum { CRUISE, REST, BURST, VOYAGE, FORAGE } Activity;
typedef struct {
    int species, growth, pace;
    uint32_t uid;
    int x, y, z, vx, vy, tx, ty, tz; // positions Q8, velocity in pixels/s
    int yaw, pitch, pitch_rate, turn, remaining, radius, margin_x, margin_y, scale;
    int turn_start, elapsed, lock_ms, bend, lead, trail, arc, effort, thrust;
    uint32_t clock;
    Activity activity;
    uint32_t animation;
} FishInstance;
typedef struct {
    int count;
    Camera camera;
    FishInstance fish[TANK_CAPACITY];
    uint32_t random;
} Aquarium;
bool aquarium_stock(Aquarium *a, uint32_t seed, const int *species, int count);
void aquarium_init(Aquarium *a, uint32_t seed);
void aquarium_step(Aquarium *a, int ms, MotionInput input);

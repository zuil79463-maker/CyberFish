#pragma once
#include <stdbool.h>
#include "render/renderer.h"
#include <stdint.h>
typedef struct {
    Aquarium tank;
    bool in_tank, vertical;
    int dx, dy;
    int fish, angle, brightness;
    int start_x, start_y, start_angle, delta;
    bool touching, dragging, transition, tilting;
    uint32_t last, pressed, hold, fade;
} Viewer;
typedef struct {
    bool down;
    int x, y;
} Touch;
void viewer_init(Viewer *v, uint32_t now);
void viewer_draw(const Viewer *v, WriteBand write);
void viewer_motion(Viewer *v, uint32_t now, Touch touch, MotionInput input);
void viewer_update(Viewer *v, uint32_t now, Touch touch, int tilt_mdeg);

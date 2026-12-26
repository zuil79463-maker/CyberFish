#include "viewer.h"
#include "fish/model.h"
#include "render/renderer.h"
#include <stdlib.h>
static int wrap(int angle) { return (angle % 360000 + 360000) % 360000; }
void viewer_init(Viewer *v, uint32_t now) { *v = (Viewer){.last = now, .brightness = 256}; }
void viewer_draw(const Viewer *v, WriteBand write) {
    if (v->in_tank)
        render_aquarium(&v->tank, write);
    else
        render_fish(v->fish, v->angle, v->last, v->brightness, write);
}

void viewer_update(Viewer *v, uint32_t now, Touch t, int tilt) {
    viewer_motion(v, now, t, (MotionInput){tilt, 0, true});
}
void viewer_motion(Viewer *v, uint32_t now, Touch t, MotionInput input) {
    int tilt = input.x;
    unsigned dt = now - v->last;
    v->last = now;
    if (dt > 100)
        dt = 100;
    if (v->transition) {
        unsigned age = now - v->fade;
        if (age >= 180 && v->delta) {
            v->fish = (v->fish + v->delta + SPECIES) % SPECIES;
            v->angle = 0;
            v->delta = 0;
        }
        v->brightness = age < 360 ? abs(180 - (int)age) * 256 / 180 : 256;
        if (age >= 360) {
            v->transition = false;
            v->hold = 0;
        }
        return;
    }
    if (v->in_tank)
        aquarium_step(&v->tank, dt, input);
    if (t.down) {
        if (!v->touching) {
            v->touching = true;
            v->dragging = v->vertical = false;
            v->pressed = now;
            v->start_x = t.x;
            v->start_y = t.y;
            v->start_angle = v->angle;
        }
        int dx = t.x - v->start_x, dy = t.y - v->start_y;
        v->dx = dx;
        v->dy = dy;
        if (!v->dragging && dx * dx + dy * dy >= 144) {
            v->dragging = true;
            v->vertical = abs(dy) > abs(dx);
        }
        if (!v->in_tank && v->dragging && !v->vertical)
            v->angle = wrap(v->start_angle + dx * 750);
        v->tilting = false;
        return;
    }
    if (v->touching) {
        v->touching = false;
        if (2 * abs(v->dy) > 3 * abs(v->dx) && (v->in_tank ? v->dy >= 80 : v->dy <= -80)) {
            v->angle = v->start_angle;
            v->in_tank = !v->in_tank;
            if (!v->tank.random)
                aquarium_init(&v->tank, now);
            v->tank.camera.vx = v->tank.camera.vy = 0;
            v->hold = 5000;
            return;
        }
        if (v->in_tank)
            return;
        if (!v->dragging && now - v->pressed < 350 &&
            (v->start_x < 60 || v->start_x >= WIDTH - 60)) {
            v->delta = v->start_x < 60 ? -1 : 1;
            v->transition = true;
            v->fade = now;
        }
        v->hold = 5000;
        return;
    }
    if (v->in_tank)
        return;
    if (abs(tilt) > 5000) {
        int speed = (abs(tilt) - 5000) * 3 / 1000;
        if (speed > 105)
            speed = 105;
        v->angle = wrap(v->angle + (int)dt * (tilt < 0 ? -speed : speed));
        v->tilting = true;
        v->hold = 5000;
    } else if (v->hold) {
        v->tilting = false;
        v->hold = v->hold > dt ? v->hold - dt : 0;
    } else
        v->angle = wrap(v->angle + 15 * (int)dt);
}

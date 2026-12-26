#include "aquarium.h"
#include "render/renderer.h"
#include <stdlib.h>

// Display length, source mesh length, cruise speed, turn time and pause probability.
static const struct {
    int size, length, speed, turn_ms, pause;
} habits[SPECIES] = {{105, 250, 48, 900, 12},  {75, 231, 43, 650, 34},   {95, 214, 36, 1000, 15},
                     {90, 210, 14, 1800, 18},  {95, 220, 31, 1150, 19},  {90, 240, 28, 1150, 35},
                     {115, 235, 27, 1350, 36}, {110, 230, 38, 1250, 18}, {125, 226, 25, 1800, 25},
                     {75, 220, 13, 1500, 40},  {90, 225, 33, 1200, 21},  {110, 226, 19, 1550, 43},
                     {85, 240, 53, 600, 12}};
static int limit(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int approach(int x, int target, int step) { return x + limit(target - x, -step, step); }
static int rnd(Aquarium *a, int n) {
    uint32_t x = a->random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    a->random = x;
    return x % n;
}
static int floor_y(int i) { return i == 5 ? 420 : 0; }
static void destination(Aquarium *a, int i, bool cruise) {
    FishInstance *f = &a->fish[i];
    int r = f->radius;
    int roll = rnd(a, 100);
    f->activity = cruise                            ? CRUISE
                  : roll < habits[i].pause          ? REST
                  : (roll > 87 && i != 3 && i != 9) ? BURST
                                                    : CRUISE;
    f->remaining = f->activity == CRUISE ? 3000 + rnd(a, 7001) : 600 + rnd(a, 1401);
    f->tx = r + rnd(a, TANK_W - 2 * r);
    f->ty = floor_y(i) + r + rnd(a, TANK_H - floor_y(i) - 2 * r);
    f->tz = rnd(a, 256);
    if (i == 3 || i == 9) {
        f->tx = limit(f->x / UNIT + rnd(a, 171) - 85, r, TANK_W - r);
        if (i == 3)
            f->ty = f->y / UNIT > r + 65 ? r : TANK_H - r;
    }
}
void aquarium_init(Aquarium *a, uint32_t seed) {
    *a = (Aquarium){.camera = {WIDTH * 128, HEIGHT * 128, 0, 0}, .random = seed ? seed : 1};
    // Distribute the first frame across the tank, with several fish in view.
    static const int start[SPECIES][2] = {
        {365, 235}, {635, 397}, {130, 125}, {802, 161}, {485, 534}, {160, 541}, {508, 343},
        {215, 356}, {620, 125}, {319, 415}, {789, 520}, {880, 338}, {481, 111}};
    for (int i = 0; i < SPECIES; i++) {
        FishInstance *f = &a->fish[i];
        f->radius = habits[i].size * 7 / 10 + 5;
        f->x = start[i][0] * UNIT;
        f->y = start[i][1] * UNIT;
        f->z = rnd(a, 256) * UNIT;
        f->animation = rnd(a, 60000);
        f->clock = f->animation;
        f->effort = 100;
        destination(a, i, true);
        f->yaw = f->turn = f->tx > start[i][0] ? 180000 : 0;
        f->scale = habits[i].size * UNIT / habits[i].length;
    }
}
static void pan(int *pos, int *speed, int tilt, int ms, int extent) {
    int target = limit(abs(tilt) - 4000, 0, 26000) * 240 / 26000;
    *speed = target ? approach(*speed, tilt < 0 ? -target : target, ms * 2) : 0;
    *pos = limit(*pos + *speed * ms * UNIT / 1000, 0, extent * UNIT);
}
// Q10 heading progress: accelerate, hold a steady angular velocity, then coast out.
static int heading(int t, int start, int end) {
    int u = limit((t - start) * 1024 / (end - start), 0, 1024);
    if (u < 192)
        return u * u / 312;
    if (u > 832)
        return 1024 - (1024 - u) * (1024 - u) / 312;
    return (u - 96) * 16 / 13;
}
static int turn_duration(int i) { return habits[i].turn_ms + (i == 3 || i == 9 ? 0 : 450); }
static int steer(Aquarium *a, int i, int wanted, int ms, bool wall) {
    FishInstance *f = a->fish + i;
    int duration = turn_duration(i);
    f->lock_ms = limit(f->lock_ms - ms, 0, 900);
    if (!f->arc && (!f->lock_ms || wall) && abs(wanted) > 3 &&
        ((wanted > 0) != (f->yaw == 180000))) {
        bool near = f->z < 48 * UNIT || (f->z < 208 * UNIT && f->tz * UNIT > f->z);
        f->arc = near ? 1 : -1;
        f->turn_start = wanted > 0 ? (near ? 0 : 360000) : 180000;
        f->turn = wanted > 0 ? 180000 : (near ? 0 : 360000);
        f->elapsed = 0;
    }
    f->bend = f->lead = f->trail = 0;
    if (f->arc) {
        f->elapsed = limit(f->elapsed + ms, 0, duration);
        int t = f->elapsed * 1024 / duration;
        int sign = f->turn > f->turn_start ? 1 : -1;
        // Same turn propagates down the spine. Store relative angles in table units.
        int torso = heading(t, 128, 832);
        int head = heading(t, 0, 704);
        int tail = heading(t, i == 6 || i == 10 ? 384 : 320, 1024);
        f->yaw = f->turn_start + sign * (180000 * torso / 1024);
        f->lead = sign * (head - torso) / 2;
        f->trail = sign * (torso - tail) / 2;
        f->bend = sign * t * (1024 - t) / 1024;
        if (t == 1024) {
            f->arc = 0;
            f->yaw = f->turn = f->turn % 360000;
            f->lock_ms = 700;
        }
    }
    return -sine_mdeg(f->yaw + 90000);
}

// Pitch is Q14, pitch_rate is Q14 per second. Smooth both the target
// response and the rate, including on the frame a turn begins or ends.
static void follow_pitch(FishInstance *f, int target, int ms) {
    int error = target - f->pitch;
    if (abs(error) < 24 && abs(f->pitch_rate) < 240) {
        f->pitch_rate = 0;
        if (!target)
            f->pitch = 0;
        return;
    }
    int desired = limit(error * 5, -8800, 8800);
    int change = (desired - f->pitch_rate) * ms / (110 + ms);
    f->pitch_rate += limit(change, -46 * ms, 46 * ms);
    int delta = f->pitch_rate * ms / 1000;
    f->pitch = limit(f->pitch + delta, -6000, 6000);
    if (abs(f->pitch) == 6000)
        f->pitch_rate = 0;
}

void aquarium_step(Aquarium *a, int ms, MotionInput input) {
    if (ms <= 0)
        return;
    ms = limit(ms, 1, 100);
    Camera *c = &a->camera;
    if (!input.valid)
        c->vx = c->vy = 0;
    else {
        pan(&c->x, &c->vx, input.x, ms, TANK_W - WIDTH);
        pan(&c->y, &c->vy, input.y, ms, TANK_H - HEIGHT);
    }
    for (int i = 0; i < SPECIES; i++) {
        FishInstance *f = &a->fish[i];
        int x = f->x / UNIT, y = f->y / UNIT, r = f->radius;
        f->remaining -= ms;
        if (!f->arc &&
            (f->remaining <= 0 || (f->activity != REST && abs(x - f->tx) + abs(y - f->ty) < 24)))
            destination(a, i, false);
        f->clock += ms;
        int speed = habits[i].speed;
        int lead = 22 + abs(f->vx) * turn_duration(i) / 2000;
        bool left = x<r + lead, right = x> TANK_W - r - lead;
        if (left && f->tx < r + 90)
            f->tx = r + 100 + rnd(a, 300);
        if (right && f->tx > TANK_W - r - 90)
            f->tx = TANK_W - r - 100 - rnd(a, 300);
        if (y < floor_y(i) + r + 18 && f->ty <= y)
            f->ty = y + 55;
        if (y > TANK_H - r - 18 && f->ty >= y)
            f->ty = y - 55;
        int dx = f->tx - x, dy = f->ty - y;
        int norm = abs(dx) + abs(dy) + 1;
        int drift = sine_mdeg((int)(f->clock % 7200) * 50);

        int pace = f->activity == REST ? 0 : f->activity == BURST ? speed * 2 : speed;
        if (i == 8) {
            int pulse = sine_mdeg((int)(f->animation % 1000000) * tank_models[i].fin_rate %
                                  1000000 * 360 / 1000);
            pace += pace * pulse / 65536;
        } // alternating paddle stroke and glide
        else
            pace += pace * drift / 98304;
        int vx = pace * dx / norm, vy = pace * dy / norm;
        if (i == 3) {
            int jet = sine_mdeg((int)(f->animation % 1000000) * tank_models[i].tail_rate % 1000000 *
                                360 / 1000);
            vy += vy * jet / 32768;
            vx += drift / 4096;
        } else if (i == 9)
            vy += drift / 4096;
        else if (f->activity != REST)
            vy += speed * drift / 122880;
        // Nearby swimmers steer away, including across the viewport boundary.
        for (int j = 0; j < SPECIES; j++)
            if (j != i) {
                int u = x - a->fish[j].x / UNIT, v = y - a->fish[j].y / UNIT;
                int dist = u * u + v * v;
                if (dist < 10816) {
                    int separation = abs(f->z - a->fish[j].z) / UNIT;
                    int weight = (10816 - dist) * limit(140 - separation, 20, 140) / 30000;
                    vx += u * weight / 72;
                    vy += v * weight / 72;
                    if (dist < 100)
                        vy += i < j ? -20 : 20;
                }
            }
        if (left)
            vx = abs(vx) + 6;
        if (right)
            vx = -abs(vx) - 6;
        if (y < floor_y(i) + r + 18)
            vy = abs(vy) + 5;
        if (y > TANK_H - r - 18)
            vy = -abs(vy) - 5;
        int forward = steer(a, i, vx, ms, left || right);
        int step = 1 + ms * speed / 450;
        bool swimmer = i != 3 && i != 9;
        bool cruising = swimmer && !f->arc;
        // Change propulsion separately from heading. At the front view the
        // swimmer travels in depth instead of sliding backwards across the LCD.
        if (i != 3) {
            int drive = abs(vx);
            if (i != 9 && pace && !left && !right)
                drive += pace / 4;
            if (f->arc) {
                // Coast into the arc, then push off as the caudal fin catches up.
                drive = drive * (320 - abs(f->lead) / 2) / 320 + speed * abs(f->trail) / 540;
                drive = limit(drive, speed / 2, speed + speed / 2);
                vy = vy * (512 - abs(f->bend)) / 512;
                if (i != 9)
                    vy += f->arc * speed * abs(f->bend) / 1024;
            }
            // Build thrust during the stroke and let it decay more slowly on the glide.
            if (cruising && i != 8) {
                int rate = tank_models[i].tail_rate;
                int beat = (int)(f->animation % 1000000) * rate % 1000000 * 360 / 1000;
                int pulse = sine_mdeg(2 * beat - 60000);
                drive += drive * pulse / 229376;
            }
            int accel = cruising && drive < f->thrust ? 1 + ms * speed / 720 : step;
            f->thrust = approach(f->thrust, limit(drive, 0, 2 * speed), accel);
            f->vx = f->thrust * forward / 16384;
            if (i != 9) {
                int climb = 4 + f->thrust / 2;
                vy = limit(vy, -climb, climb);
            }
        } else
            f->vx = approach(f->vx, limit(vx, -speed, speed), step);
        // Lead the climb with the nose. Vertical velocity follows the body
        // instead of sliding toward a target while the fish is horizontal.
        if (cruising) {
            // Ignore one-pixel/s rounding noise and avoid amplifying it near rest.
            int climb = vy - limit(vy, -1, 1);
            int target = limit(-climb * 16384 / limit(f->thrust, speed / 2, 2 * speed), -6000, 6000);
            follow_pitch(f, target, ms);
            int lift = -f->pitch * f->thrust / 16384;
            vy = lift + limit(vy - lift, -1, 1);
        }
        f->vy = approach(f->vy, limit(vy, -speed, speed), step);
        f->x = limit(f->x + f->vx * ms * UNIT / 1000, r * UNIT, (TANK_W - r) * UNIT);
        f->y = limit(f->y + f->vy * ms * UNIT / 1000, (floor_y(i) + r) * UNIT, (TANK_H - r) * UNIT);
        if (f->arc && i != 3) {
            int along = abs(sine_mdeg(f->yaw));
            int advance = (along * (speed + f->thrust) >> 14) * ms / 4;
            f->z = limit(f->z + f->arc * advance, 0, 255 * UNIT);
        } else
            f->z = approach(f->z, f->tz * UNIT, ms * 5);
        f->scale = habits[i].size * (224 + f->z / 1024) / habits[i].length;
        int slope = -limit(f->vy * 16000 / (speed + abs(f->vx)), -5500, 5500);
        if (!cruising)
            follow_pitch(f, i == 3 || i == 9 ? 0 : slope, ms);
        int intensity = limit((f->thrust + abs(f->vy)) * 85 / speed + abs(f->bend) / 4, 0, 150);
        f->effort = approach(f->effort, 24 + intensity, 1 + ms / 5);
        int tempo = i == 3 ? 100 : 52 + f->effort / 2;
        f->animation += ms * tempo / 100;
    }
}

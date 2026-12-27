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
// Side and vertical reach in model pixels, including moving fins. The
// larger culling radius is independent of the swimming limits.
static const int reach[SPECIES][2] = {{133, 95},  {114, 77},  {117, 94}, {105, 134}, {121, 87},
                                      {126, 82},  {125, 110}, {158, 117}, {135, 101}, {88, 139},
                                      {155, 119}, {132, 118}, {130, 90}};
static void margins(FishInstance *f, int i) {
    f->margin_x = (reach[i][0] * f->scale + 255) / UNIT + 3;
    f->margin_y = (reach[i][1] * f->scale + 255) / UNIT + 3;
}
// Relative habitat weights from surface to bottom, then long cruise chance (%).
static const struct {
    int layer[4], voyage;
} habitat[SPECIES] = {{{5, 5, 5, 5}, 42}, {{4, 6, 6, 4}, 10}, {{9, 7, 4, 2}, 30},
                      {{9, 7, 3, 1}, 0},  {{4, 7, 7, 4}, 26}, {{0, 0, 2, 9}, 16},
                      {{9, 7, 3, 2}, 20}, {{1, 3, 7, 9}, 30}, {{5, 5, 5, 5}, 46},
                      {{4, 6, 6, 4}, 0},  {{2, 4, 7, 9}, 24}, {{1, 3, 6, 9}, 14},
                      {{5, 5, 5, 5}, 40}};
enum { COLS = 4, ROWS = 4, CELLS = COLS * ROWS, CW = TANK_W / COLS, CH = TANK_H / ROWS };
static int cell(int x, int y) {
    return limit(x / CW, 0, COLS - 1) + COLS * limit(y / CH, 0, ROWS - 1);
}
static void destination(Aquarium *a, int slot, bool first) {
    FishInstance *f = a->fish + slot;
    int i = f->species;
    int x = f->x / UNIT, y = f->y / UNIT;
    int roll = rnd(a, 100);
    f->activity = first                                        ? CRUISE
                  : roll < habits[i].pause                     ? REST
                  : roll < habits[i].pause + habitat[i].voyage ? VOYAGE
                  : roll >= 88 && i != 3 && i != 9             ? BURST
                                                               : CRUISE;
    f->remaining = f->activity == VOYAGE   ? 15000 + rnd(a, 15001)
                   : f->activity == CRUISE ? 3000 + rnd(a, 7001)
                                           : 600 + rnd(a, 1401);
    if (f->activity == REST) {
        f->tx = x;
        f->ty = y;
        f->tz = f->z / UNIT;
        return;
    }
    // Count current occupants twice and incoming swimmers once. Recompute only
    // on retarget, so crossing a cell boundary cannot trigger a sudden turn.
    int load[CELLS] = {0};
    for (int j = 0; j < a->count; j++)
        if (j != slot) {
            FishInstance *g = a->fish + j;
            int here = cell(g->x / UNIT, g->y / UNIT), there = cell(g->tx, g->ty);
            load[here] += 2;
            if (g->remaining > 0 && g->activity != REST && there != here)
                load[there]++;
        }
    static const int space[] = {100, 76, 54, 31, 16, 9, 5, 3, 1};
    int cumulative[CELLS], total = 0;
    for (int k = 0; k < CELLS; k++) {
        int col = k % COLS, row = k / COLS;
        int dx = abs(col * CW + CW / 2 - x), dy = abs(row * CH + CH / 2 - y);
        int w = space[limit(load[k], 0, 8)] * habitat[i].layer[row];
        if (row * CH + CH <= floor_y(i) + f->margin_y)
            w = 0;
        if ((i == 2 || i == 4) && (col == 0 || col == COLS - 1))
            w *= 2;
        if (f->activity == VOYAGE) {
            if (dx < CW + CW / 2 || (col != 0 && col != COLS - 1))
                w = 0;
            else if (dy < CH)
                w *= 4;
        } else {
            // Local moves are more likely to reach the selected cell before timeout.
            if (dx < CW)
                w *= 2;
            if (col == x / CW && row != y / CH)
                w *= 2;
            if (dy < CH)
                w *= 3;
            if (i == 1 || i == 9 || i == 3)
                w = w * 300 / (60 + dx + dy);
            if ((col * CW + CW / 2 > x) == (f->yaw == 180000))
                w *= 2;
        }
        total += w;
        cumulative[k] = total;
    }
    int pick = rnd(a, total), k = 0;
    while (pick >= cumulative[k])
        k++;
    int col = k % COLS, row = k / COLS;
    f->tx = col * CW + rnd(a, CW);
    f->ty = limit(row * CH + rnd(a, CH), floor_y(i) + f->margin_y, TANK_H - f->margin_y);
    f->tz = rnd(a, 256);
    if (f->activity == VOYAGE) {
        // Finish near the far side. Allow slow swimmers enough time to cross.
        int inset = f->margin_x + 8 + rnd(a, 45);
        f->tx = col == 0 ? inset : TANK_W - inset;
        int travel = (abs(x - f->tx) + abs(y - f->ty)) * 1000 / habits[i].speed;
        f->remaining = limit(travel + 3500, f->remaining, 30000);
    } else if (i == 1 || i == 3 || i == 9) {
        int reach_x = i == 1 ? 185 : 85;
        f->tx = limit(f->tx, x - reach_x, x + reach_x);
        f->ty = limit(f->ty, y - 155, y + 155);
    }
}

// Predict close passes half a second ahead. Split depth first; only near
// neighbours require vertical steering or braking. Never reverse the heading.
static int avoid(const Aquarium *a, int slot, int *vx, int *vy) {
    const FishInstance *f = a->fish + slot;
    int i = f->species;
    int depth = 0, lift = 0, brake = 0;
    for (int j = 0; j < a->count; j++)
        if (j != slot) {
            const FishInstance *g = a->fish + j;
            int dx = (f->x - g->x) / UNIT, dy = (f->y - g->y) / UNIT;
            int dz = (f->z - g->z) / UNIT;
            if (abs(dx) > 220 || abs(dy) > 170 || abs(dz) >= 88)
                continue;
            int u = dx + (f->vx - g->vx) / 2, v = dy + (f->vy - g->vy) / 2;
            int distance = u * u + v * v;
            if (distance >= 14400)
                continue;
            int pressure = (14400 - distance) * (88 - abs(dz)) / 14400;
            depth += (f->z == g->z ? slot < j : f->z < g->z) ? -pressure : pressure;
            if (distance < 10000 && abs(dz) < 58) {
                lift += (abs(dy) < 6 ? slot < j : dy < 0) ? -pressure : pressure;
                if (dx * (*vx) < 0 && distance < 6400)
                    brake = limit(brake + pressure, 0, 80);
            }
        }
    int speed = habits[i].speed;
    *vy += limit(lift * speed / 120, -speed / 2, speed / 2);
    *vx = *vx * (160 - brake) / 160;
    return limit(depth, -90, 90);
}
void aquarium_init(Aquarium *a, uint32_t seed) {
    aquarium_stock(a, seed, NULL, SPECIES);
}
bool aquarium_stock(Aquarium *a, uint32_t seed, const int *species, int count) {
    if (count < 1 || count > TANK_CAPACITY)
        return false;
    for (int j = 0; species && j < count; j++)
        if ((unsigned)species[j] >= SPECIES)
            return false;
    *a = (Aquarium){.count = count, .camera = {WIDTH * 128, HEIGHT * 128, 0, 0}, .random = seed ? seed : 1};
    // Distribute the first frame across the tank, with several fish in view.
    static const int start[SPECIES][2] = {
        {365, 235}, {635, 397}, {130, 125}, {802, 161}, {485, 534}, {160, 541}, {508, 343},
        {215, 356}, {620, 125}, {319, 415}, {789, 520}, {880, 338}, {481, 111}};
    for (int slot = 0; slot < a->count; slot++) {
        FishInstance *f = a->fish + slot;
        int i = f->species = species ? species[slot] : slot%SPECIES;
        f->uid = slot + 1;
        f->growth = f->pace = 100;
        f->radius = habits[i].size * 7 / 10 + 5;
        if (slot<SPECIES) {
            f->x = start[slot][0] * UNIT;
            f->y = start[slot][1] * UNIT;
        } else {
            // Stagger additional arrivals across the tank.
            int j=slot-SPECIES;
            f->x=(105+(j*277)%750)*UNIT;
            f->y=(95+(j*163)%450)*UNIT;
        }
        f->z = rnd(a, 256) * UNIT;
        f->animation = rnd(a, 60000);
        f->clock = f->animation;
        f->effort = 100;
        f->scale = habits[i].size * UNIT / habits[i].length;
        margins(f, i);
        if (species) {
            if (count <= 3) {
                f->x = (330 + slot * 150) * UNIT;
                f->y = (245 + slot * 72) * UNIT;
            }
            f->y = limit(f->y, (floor_y(i) + f->margin_y) * UNIT, (TANK_H - f->margin_y) * UNIT);
        }
    }
    for (int slot = 0; slot < a->count; slot++) {
        FishInstance *f = a->fish + slot;
        destination(a, slot, true);
        f->yaw = f->turn = f->tx > f->x / UNIT ? 180000 : 0;
    }
    return true;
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
static int turn_duration(int i) {
    int base_ms = habits[i].turn_ms + (i == 3 || i == 9 ? 0 : 450);
    return base_ms * 120 / 100;
}
static int steer(Aquarium *a, int slot, int wanted, int ms, bool wall) {
    FishInstance *f = a->fish + slot;
    int i = f->species;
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
    for (int slot = 0; slot < a->count; slot++) {
        FishInstance *f = a->fish + slot;
        int i = f->species;
        if (!f->pace) {
            // Ease into a slow descent, then follow the floating target.
            // Keeping the live position and ramp on the fish also preserves
            // a half-finished descent across save/load.
            f->clock+=ms;
            f->animation+=ms/4;
            if (f->arc) steer(a,slot,0,ms,false);
            f->effort=approach(f->effort,0,ms/5);
            f->remaining=limit(f->remaining-ms,0,1000);
            int phase=(int)(f->clock%6000)*60+(int)(f->uid%8)*45000;
            f->ty=TANK_H-f->margin_y-24;
            int target=f->ty*UNIT+6*UNIT*sine_mdeg(phase)/16384;
            int speed=limit(abs(target-f->y)/2,7*UNIT,24*UNIT);
            int step=(int)((int64_t)speed*ms*(1000-f->remaining)/1000000);
            f->y=approach(f->y,target,step);
            f->pitch=approach(f->pitch,1800*sine_mdeg(phase+90000)/16384,ms*4);
            continue;
        }
        int x = f->x / UNIT, y = f->y / UNIT;
        f->remaining -= ms;
        if (!f->arc &&
            (f->remaining <= 0 || (f->activity != REST && f->activity != FORAGE && abs(x - f->tx) + abs(y - f->ty) < 24)))
            destination(a, slot, false);
        f->clock += ms;
        int speed = habits[i].speed * f->pace / 100;
        // Upright swimmers need a short dorsal-fin sprint to keep up with
        // the faster pellets (up to 17 px/s versus 13 px/s at rest).
        if (i==9 && f->activity==FORAGE) speed=speed*3/2;
        // Reserve only the approach leg of a turn, not a full half-turn.
        int gap_x = (x < TANK_W / 2 ? x : TANK_W - x) - f->margin_x;
        int gap_top = y - floor_y(i) - f->margin_y;
        int gap_bottom = TANK_H - y - f->margin_y;
        int lead = 5 + abs(f->vx) * turn_duration(i) / 3200;
        bool left = x < TANK_W / 2 && gap_x <= lead;
        bool right = x >= TANK_W / 2 && gap_x <= lead;
        // Retain the tangential destination. A short local reflection replaces
        // the old random 100-399 pixel push back toward mid-tank.
        if (f->activity == VOYAGE && ((left && f->tx <= x) || (right && f->tx >= x)))
            f->remaining = 0;
        if (left && f->tx <= x)
            f->tx = x + 48;
        if (right && f->tx >= x)
            f->tx = x - 48;
        if (gap_top <= 6 && f->ty <= y)
            f->ty = y + 28;
        if (gap_bottom <= 6 && f->ty >= y)
            f->ty = y - 28;
        int dx = f->tx - x, dy = f->ty - y;
        bool foraging=f->activity==FORAGE;
        int norm = abs(dx) + abs(dy) + 1;
        int drift = sine_mdeg((int)(f->clock % 7200) * 50);

        int pace = f->activity == REST ? 0 : (f->activity == BURST || f->activity==FORAGE) ? speed * 2 : speed;
        if (i == 8) {
            int pulse = sine_mdeg((int)(f->animation % 1000000) * tank_models[i].fin_rate %
                                  1000000 * 360 / 1000);
            pace += pace * pulse / 65536;
        } // alternating paddle stroke and glide
        else
            pace += pace * drift / 98304;
        int vx = pace * dx / norm, vy = pace * dy / norm;
        if (f->activity == VOYAGE && abs(dx) > 30)
            vx = dx > 0 ? limit(vx, pace * 3 / 4, pace) : -limit(-vx, pace * 3 / 4, pace);
        if (i == 3) {
            int jet = sine_mdeg((int)(f->animation % 1000000) * tank_models[i].tail_rate % 1000000 *
                                360 / 1000);
            vy += vy * jet / 32768;
            vx += drift / 4096;
        } else if (i == 9)
            vy += drift / 4096;
        else if (f->activity != REST)
            vy += speed * drift / 122880;
        // Brake near food and trim depth with the paired fins. The normal
        // cruise constraint alone makes slow species circle a sinking target.
        if (foraging) {
            int brake=limit((abs(dx)+abs(dy))*256/105,88,256);
            vx=vx*brake/256;
            vy=limit(dy*2,-speed,speed);
        }
        int depth_push = avoid(a, slot, &vx, &vy);
        if (left && vx < 0)
            vx = limit(-vx, 5, speed);
        if (right && vx > 0)
            vx = -limit(vx, 5, speed);
        if (gap_top <= 6 && vy < 0)
            vy = 4;
        if (gap_bottom <= 6 && vy > 0)
            vy = -4;
        int forward = steer(a, slot, vx, ms, left || right);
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
                int climb = (foraging ? speed : 4) + f->thrust / 2;
                vy = limit(vy, -climb, climb);
            }
        } else
            f->vx = approach(f->vx, limit(vx, -speed, speed), step);
        // Lead the climb with the nose. Vertical velocity follows the body
        // instead of sliding toward a target while the fish is horizontal.
        if (cruising) {
            // Ignore one-pixel/s rounding noise and avoid amplifying it near rest.
            int climb = vy - limit(vy, -1, 1);
            int target =
                limit(-climb * 16384 / limit(f->thrust, speed / 2, 2 * speed), -6000, 6000);
            follow_pitch(f, target, ms);
            int lift = -f->pitch * f->thrust / 16384;
            int trim=foraging ? speed*2/3 : 1;
            vy = lift + limit(vy - lift, -trim, trim);
        }
        f->vy = approach(f->vy, limit(vy, -speed, speed), step);
        if (f->arc && i != 3) {
            int along = abs(sine_mdeg(f->yaw));
            int advance = (along * (speed + f->thrust) >> 14) * ms / 4;
            f->z = limit(f->z + f->arc * advance, 0, 255 * UNIT);
        } else
            f->z = limit(approach(f->z, f->tz * UNIT, ms * 5) + depth_push * ms / 4, 0, 255 * UNIT);
        f->scale = habits[i].size * (224 + f->z / 1024) / habits[i].length;
        f->scale = f->scale * f->growth / 100;
        margins(f, i);
        f->x = limit(f->x + f->vx * ms * UNIT / 1000, f->margin_x * UNIT,
                     (TANK_W - f->margin_x) * UNIT);
        f->y = limit(f->y + f->vy * ms * UNIT / 1000, (floor_y(i) + f->margin_y) * UNIT,
                     (TANK_H - f->margin_y) * UNIT);
        int slope = -limit(f->vy * 16000 / (speed + abs(f->vx)), -5500, 5500);
        if (!cruising)
            follow_pitch(f, i == 3 || i == 9 ? 0 : slope, ms);
        int intensity = limit((f->thrust + abs(f->vy)) * 85 / speed + abs(f->bend) / 4, 0, 150);
        f->effort = approach(f->effort, 24 + intensity, 1 + ms / 5);
        int tempo = i == 3 ? 100 : 52 + f->effort / 2;
        if (i==9 && foraging) tempo+=24;
        // Retain sub-millisecond beats instead of truncating each frame.
        int remainder=(int)((f->clock-ms)%100)*tempo%100;
        f->animation+=(ms*tempo+remainder)/100;
    }
}

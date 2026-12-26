#include "render/renderer.h"
#include "viewer.h"
#include "fish/model.h"
#include "drivers/tilt.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char frame[HEIGHT][WIDTH][3], expected[HEIGHT][WIDTH][3];
static void paint(int x, int y, int w, int h, const uint8_t *rgb) {
    assert(x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= WIDTH && y + h <= HEIGHT);
    assert(w * h * 3 <= BAND_BYTES && (w % 4) == 0);
    for (int i = 0; i < h; i++)
        memcpy(&frame[y + i][x][0], rgb + i * w * 3, w * 3);
}
static void verify_frames(void) {
    int levels[4] = {0};
    for (int k = 0; k < SPECIES; k++) {
        const uint8_t *entry = catalog + offsets[k];
        assert(entry[0] >= 1 && entry[0] <= 3);
        levels[entry[0]]++;
        for (int deg = 0; deg < 360; deg++) {
            int angle = deg * 1000, now = deg * 67;
            render_fish(k, angle, now, 256, paint);
            int visible = 0;
            for (int y = 36; y < 280; y += 4)
                for (int x = 64; x < 416; x += 4)
                    visible += !!(frame[y][x][0] || frame[y][x][1] || frame[y][x][2]);
            assert(visible > 40);
            memcpy(expected, frame, sizeof frame);
            memset(frame, 0, sizeof frame);
            reset_damage();
            render_fish(k, angle, now, 256, paint);
            assert(memcmp(frame, expected, sizeof frame) == 0);
        }
        render_fish(k, 0, 0, 256, paint);
        memcpy(expected, frame, sizeof frame);
        render_fish(k, 360000, 0, 256, paint);
        assert(memcmp(frame, expected, sizeof frame) == 0);
        render_fish(k, 0, 370, 256, paint);
        assert(memcmp(frame, expected, sizeof frame) != 0);
        render_fish(k, 0, 370, 0, paint);
        memset(expected, 0, sizeof expected);
        assert(memcmp(frame, expected, sizeof frame) == 0);
    }
    assert(levels[1] == SPECIES && !levels[2] && !levels[3]);
}
static void verify_controls(void) {
    Viewer v;
    Touch up = {0}, left = {true, 20, 100}, right = {true, 460, 100}, center = {true, 260, 100};
    viewer_init(&v, 0);
    for (int i = 1; i <= 480; i++)
        viewer_update(&v, i * 50, up, 0);
    assert(v.angle == 0 && v.fish == 0);
    viewer_update(&v, 24050, left, 0);
    viewer_update(&v, 24100, center, -35000);
    assert(v.angle == 180000);
    viewer_update(&v, 24150, up, 0);
    assert(!v.transition);
    for (int i = 1; i <= 100; i++)
        viewer_update(&v, 24150 + i * 50, up, 0);
    assert(v.angle == 180000);
    viewer_update(&v, 29200, up, 0);
    assert(v.angle == 180750);
    viewer_update(&v, 29250, left, 0);
    viewer_update(&v, 29300, up, 0);
    viewer_update(&v, 29480, up, 0);
    assert(v.brightness == 0 && v.fish == SPECIES - 1);
    viewer_update(&v, 29670, up, 0);
    assert(v.brightness == 256 && v.angle == 0);
    viewer_update(&v, 29720, right, 0);
    viewer_update(&v, 29770, up, 0);
    viewer_update(&v, 30150, up, 0);
    assert(v.fish == 0);
    viewer_update(&v, 30200, up, -15000);
    assert(v.angle == 358500 && v.fish == 0);
    viewer_update(&v, 30250, up, 4900);
    assert(v.angle == 358500);
    viewer_update(&v, 30300, right, 0);
    viewer_update(&v, 30800, up, 0);
    assert(!v.transition);
}
static void verify_motion(void) {
    TiltFilter s = {0};
    uint8_t data[14] = {0, 0, 0, 0, 64, 0};
    for (int i = 0; i < 40; i++)
        assert(tilt_sample(&s, i * 50, data, 0) == 0);
    TiltFilter vertical = s;
    data[2] = 32;
    data[4] = 55;
    for (int i = 41; i < 90; i++)
        tilt_sample(&vertical, i * 50, data, 0);
    assert(vertical.vertical > 29 && vertical.vertical < 31);
    data[2] = 0;
    data[4] = 64;
    data[10] = 0xf0;
    data[11] = 0xa6; // gyro Y, -30 degrees/s
    assert(tilt_sample(&s, 2000, data, 0) > 1000);
    data[10] = data[11] = 0;
    data[0] = 32;
    data[4] = 55;
    int a = 0;
    for (int i = 41; i < 90; i++)
        a = tilt_sample(&s, i * 50, data, 0);
    assert(a > 29000 && a < 31000);
    data[0] = 224;
    for (int i = 90; i < 140; i++)
        a = tilt_sample(&s, i * 50, data, 0);
    assert(a < -29000 && a > -31000);
}
static void swipe(Viewer *v, int t, int x, int dy) {
    viewer_update(v, t, (Touch){true, 240, 160}, 0);
    viewer_update(v, t + 50, (Touch){true, 240 + x, 160 + dy}, 0);
    viewer_update(v, t + 100, (Touch){0}, 0);
}

static void verify_tank(void) {
    Viewer v;
    viewer_init(&v, 0);
    v.fish = 6;
    v.angle = 49000;
    swipe(&v, 10, 0, -79);
    assert(!v.in_tank);
    swipe(&v, 120, 10, -95);
    assert(v.in_tank && v.tank.camera.x == 240 * UNIT);
    for (int n = 0; n < 80; n++)
        aquarium_step(&v.tank, 50, (MotionInput){30000, -30000, true});
    assert(v.tank.camera.x == 480 * UNIT && v.tank.camera.y == 0);
    for (int n = 0; n < 25; n++)
        aquarium_step(&v.tank, 50, (MotionInput){-18000, 18000, true});
    for (int n = 0; n < 5; n++)
        aquarium_step(&v.tank, 50, (MotionInput){0, 0, true});
    int x = v.tank.camera.x, y = v.tank.camera.y;
    aquarium_step(&v.tank, 50, (MotionInput){3900, -3900, true});
    assert(x == v.tank.camera.x && y == v.tank.camera.y && y > 0 && x < 480 * UNIT);
    aquarium_step(&v.tank, 50, (MotionInput){-30000, 30000, true});
    x = v.tank.camera.x;
    y = v.tank.camera.y;
    aquarium_step(&v.tank, 50, (MotionInput){0});
    assert(x == v.tank.camera.x && y == v.tank.camera.y);
    swipe(&v, 300, 0, 96);
    assert(!v.in_tank && v.fish == 6 && v.angle == 49000);
    viewer_draw(&v, paint);
    swipe(&v, 500, 0, -96);
    assert(v.tank.camera.x == x && v.tank.camera.y == y);
    aquarium_init(&v.tank, 1234);
    unsigned turning = 0, voyages = 0;
    int previous_arc[SPECIES] = {0}, turns = 0, near_pairs = 0;
    int edge_samples = 0, center_samples = 0;
    int last_pitch[SPECIES] = {0}, last_step[SPECIES] = {0};
    for (int t = 0; t < 36000; t++) {
        aquarium_step(
            &v.tank, 50,
            (MotionInput){(t / 70 % 2 ? 1 : -1) * 30000, (t / 51 % 2 ? 1 : -1) * 21000, true});
        for (int k = 0; k < SPECIES; k++) {
            FishInstance *f = v.tank.fish + k;
            assert(f->x >= f->margin_x * UNIT && f->x <= (TANK_W - f->margin_x) * UNIT);
            assert(f->y >= ((k == 5 ? 420 : 0) + f->margin_y) * UNIT &&
                   f->y <= (TANK_H - f->margin_y) * UNIT);
            if (f->activity == VOYAGE)
                voyages |= 1u << k;
            turns += f->arc && !previous_arc[k];
            previous_arc[k] = f->arc;
            for (int j = 0; j < k; j++) {
                FishInstance *other = &v.tank.fish[j];
                int dx = f->x / UNIT - other->x / UNIT, dy = f->y / UNIT - other->y / UNIT;
                if (dx * dx + dy * dy < 3600 && abs(f->z - other->z) < 40 * UNIT)
                    near_pairs++;
            }
            int x_pos = f->x / UNIT, y_pos = f->y / UNIT;
            edge_samples += x_pos < 120 || x_pos >= 840 || y_pos < 120 || y_pos >= 520;
            center_samples += x_pos >= 240 && x_pos < 720 && y_pos >= 160 && y_pos < 480;
            assert(f->yaw >= 0 && f->yaw <= 360000);
            // Bound the frame-to-frame pitch acceleration at 20 Hz, even
            // when avoidance, target changes or banked turns reverse a climb.
            int step = f->pitch - last_pitch[k];
            assert(abs(step) <= 440 && abs(step - last_step[k]) <= 320);
            last_pitch[k] = f->pitch;
            last_step[k] = step;
            assert(abs(f->bend) <= 256 && f->effort >= 24 && f->effort <= 174);
            if (k != 3)
                assert(f->vx * sine_mdeg(f->yaw + 90000) <= 0);
            if (abs(f->yaw % 180000 - 90000) < 12000)
                turning |= 1u << k;
        }
        if (t < 250 || t % 300 == 0) {
            viewer_draw(&v, paint);
            memcpy(expected, frame, sizeof frame);
            reset_damage();
            memset(frame, 0, sizeof frame);
            viewer_draw(&v, paint);
            assert(memcmp(expected, frame, sizeof frame) == 0);
        }
    }
    printf("Tank occupancy: edges %.2f%%, center %.2f%%\n", edge_samples * 100. / (36000 * SPECIES),
           center_samples * 100. / (36000 * SPECIES));
    printf("Turns %d, close pair samples %d\n", turns, near_pairs);
    assert(voyages == (((1u << SPECIES) - 1) & ~(1u << 3) & ~(1u << 9)));
    assert(turns < 2600 && near_pairs < 5000);
    assert(edge_samples > 36000 * SPECIES * 25 / 100);
    assert(center_samples < 36000 * SPECIES * 45 / 100);
    assert(turning == (1u << SPECIES) - 1);
    v.tank.camera = (Camera){0};
    for (int k = 0; k < SPECIES; k++) {
        v.tank.fish[k].x = 800 * UNIT;
        v.tank.fish[k].y = 500 * UNIT;
    }
    viewer_draw(&v, paint);
    memset(expected, 0, sizeof expected);
    assert(memcmp(expected, frame, sizeof frame) == 0);
    for (int k = 0; k < SPECIES; k++) {
        v.tank.fish[k].x = v.tank.camera.x + 240 * UNIT;
        v.tank.fish[k].y = v.tank.camera.y + 160 * UNIT;
    }
    viewer_draw(&v, paint);
    swipe(&v, 750, 0, 100);
    viewer_draw(&v, paint);
    memcpy(expected, frame, sizeof frame);
    reset_damage();
    memset(frame, 0, sizeof frame);
    viewer_draw(&v, paint);
    assert(memcmp(expected, frame, sizeof frame) == 0);
    puts("PASS: aquarium swipes, pan, 30 simulated minutes, redraw and overlap");
}
static void verify_turns(void) {
    Aquarium a;
    aquarium_init(&a, 42);
    FishInstance *f = &a.fish[6];
    for (int i = 0; i < SPECIES; i++)
        a.fish[i].x = 90 * UNIT;
    f->yaw = f->turn = 0;
    for (int pass = 0; pass < 4; pass++) {
        f->x = 480 * UNIT;
        f->y = 320 * UNIT;
        f->z = 128 * UNIT;
        f->tx = pass % 2 ? 180 : 780;
        f->ty = 320;
        f->tz = pass < 2 ? 255 : 0;
        f->remaining = 4000;
        f->lock_ms = 0;
        int head = 0, tail = 0, peak_head = 0, peak_tail = 0;
        int last_head = 0, last_tail = 0;
        // A halfmoon turn takes 2160 ms, rounded up to the next 50 ms frame.
        for (int n = 1; n <= 44; n++) {
            int old = f->z;
            aquarium_step(&a, 50, (MotionInput){0});
            assert((f->arc != 0) == (n < 44));
            assert(pass < 2 ? f->z >= old : f->z <= old);
            int body = (pass % 2 ? 180000 - abs(f->yaw - 180000) : abs(f->yaw - 180000));
            body = 512 - body * 512 / 180000;
            int nose = body + abs(f->lead), tip = body - abs(f->trail);
            assert(nose >= last_head - 1 && tip >= last_tail - 1);
            assert(nose <= last_head + 32 && tip <= last_tail + 32);
            last_head = nose;
            last_tail = tip;
            if (abs(f->lead) > peak_head) {
                peak_head = abs(f->lead);
                head = n;
            }
            if (abs(f->trail) > peak_tail) {
                peak_tail = abs(f->trail);
                tail = n;
            }
            render_aquarium(&a, paint);
        }
        assert(head > 0 && tail > head && !f->arc && !f->lead && !f->trail);
        assert(f->yaw == (pass % 2 ? 0 : 180000));
    }
    puts("PASS: four turn directions, spine timing and depth");
}
static void verify_glide(void) {
    Aquarium tank;
    aquarium_init(&tank, 42);
    for (int k = 1; k < SPECIES; k++)
        tank.fish[k].x = 85 * UNIT;
    FishInstance *f = tank.fish;
    f->x = 650 * UNIT;
    f->y = 330 * UNIT;
    f->tx = 140;
    f->ty = 140;
    f->yaw = f->turn = 0;
    f->remaining = 10000;
    for (int t = 0; t < 80; t++) {
        if (t == 20)
            f->activity = BURST;
        if (t == 40)
            f->activity = REST;
        int old = f->vx;
        aquarium_step(&tank, 50, (MotionInput){0});
        assert(!f->arc && abs(f->vx - old) <= 7);
        if (t == 19)
            assert(f->vy < 0 && f->pitch > 0);
        if (t == 39)
            assert(f->thrust > 48);
    }
    assert(!f->vx && !f->vy && !f->pitch && f->effort == 24);
    puts("PASS: cruise, climb, burst and glide to rest");
}
int main(void) {
    verify_motion();
    verify_controls();
    verify_frames();
    verify_tank();
    verify_turns();
    verify_glide();
    puts("PASS: gestures, wrap, tilt, fade, 4680 angles, damage reconstruction and animation");
}

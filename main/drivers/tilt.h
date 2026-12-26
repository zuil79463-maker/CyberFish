#pragma once
#include <math.h>
#include <stdint.h>
typedef struct {
    uint32_t last;
    float neutral, filtered, vertical, bias[3], gravity[3];
    int samples;
} TiltFilter;
static int16_t word(const uint8_t *p) { return (int16_t)((p[0] << 8) | p[1]); }

// Called at the frame cadence. Startup estimates the resting gravity vector and gyro drift.
static int tilt_sample(TiltFilter *s, uint32_t now, const uint8_t data[14], int x) {
    float dt = fminf((now - s->last) * .001f, .1f);
    s->last = now;
    float accel[3], gyro[3];
    const int y = (x + 1) % 3, z = (x + 2) % 3;
    for (int i = 0; i < 3; i++) {
        accel[i] = word(data + 2 * i) / 16384.f;
        gyro[i] = word(data + 8 + 2 * i) / 131.f;
    }
    // Measure the horizontal component relative to gravity, independent of upright/flat mounting.
    float angle = atan2f(accel[x], hypotf(accel[y], accel[z])) * 57.29578f;
    if (s->samples < 40) {
        for (int i = 0; i < 3; i++) {
            s->bias[i] += gyro[i] / 40;
            s->gravity[i] += accel[i] / 40;
        }
        s->neutral += angle / 40;
        s->samples++;
        return 0;
    }
    float norm = hypotf(s->gravity[y], s->gravity[z]);
    float rate = ((gyro[z] - s->bias[z]) * s->gravity[y] - (gyro[y] - s->bias[y]) * s->gravity[z]) /
                 fmaxf(.1f, norm);
    float gain = dt / (.28f + dt);
    s->filtered = (1 - gain) * (s->filtered + rate * dt) + gain * (angle - s->neutral);
    // Second axis is perpendicular to the calibrated gravity and screen X.
    // This also works with an upright display whose normal is horizontal.
    float up = (accel[y] * s->gravity[z] - accel[z] * s->gravity[y]) / fmaxf(.1f, norm);
    float forward = (accel[y] * s->gravity[y] + accel[z] * s->gravity[z]) / fmaxf(.1f, norm);
    float pitch = atan2f(up, hypotf(forward, accel[x])) * 57.29578f;
    s->vertical = (1 - gain) * (s->vertical + (gyro[x] - s->bias[x]) * dt) + gain * pitch;
    return (int)(s->filtered * 1000);
}

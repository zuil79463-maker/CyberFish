#pragma once
#include <stdint.h>
#include "aquarium.h"
enum { WIDTH = 480, HEIGHT = 320, BAND = 12, BAND_BYTES = WIDTH * BAND * 3 };
typedef void (*WriteBand)(int x, int y, int w, int h, const uint8_t *rgb);
void render_fish(int species, int angle_mdeg, uint32_t ms, int brightness, WriteBand write);
void render_aquarium(const Aquarium *tank, WriteBand write);
void reset_damage(void);
int32_t sine_mdeg(int angle);

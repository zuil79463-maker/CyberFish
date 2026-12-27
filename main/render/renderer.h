#pragma once
#include <stdint.h>
#include "aquarium.h"
enum { WIDTH = 480, HEIGHT = 320, BAND = 12, BAND_BYTES = WIDTH * BAND * 3 };
typedef void (*WriteBand)(int x, int y, int w, int h, const uint8_t *rgb);
void render_fish(int species, int angle_mdeg, uint32_t ms, int brightness, WriteBand write);
void render_swimmer(const FishInstance *pose, WriteBand write);
void mouth_position(const FishInstance *fish, int jaw, int *x, int *y);
void render_feeding(const Aquarium *tank, const int *jaw, WriteBand write);
void render_aquarium(const Aquarium *tank, WriteBand write);
#ifdef _WIN32
// Desktop-only 2x pixel output. World coordinates and hit testing stay unchanged.
void render_desktop(const Aquarium *tank,const int *jaw,WriteBand write);
#endif
void reset_damage(void);
int32_t sine_mdeg(int angle);

void render_variant(int species,int angle,uint32_t ms,int brightness,uint32_t dna,WriteBand write);
void swim_variant(const FishInstance *pose,uint32_t dna,WriteBand write);
#ifdef _WIN32
void tank_variants(const Aquarium *tank,const int *jaw,const uint32_t *dna,WriteBand write);
#endif

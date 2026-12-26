#pragma once
#include "viewer.h"
void display_init(void);
void display_send(int x, int y, int w, int h, const uint8_t *rgb);
void display_flush(void);
void display_clear(void);
void display_test(void);
void touch_init(void);
Touch touch_read(void);
void motion_init(void);
MotionInput motion_read(uint32_t now);

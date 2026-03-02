#pragma once
#include <stdint.h>
#include <stdbool.h>

#define OLED_W 128
#define OLED_H 64

void fb_set_pixel(uint8_t *fb, int x, int y, bool on);
void fb_clear(uint8_t *fb);
void fb_draw_rect(uint8_t *fb, int x0, int y0, int x1, int y1, bool on, bool filled);
void fb_draw_line(uint8_t *fb, int x0, int y0, int x1, int y1, bool on);

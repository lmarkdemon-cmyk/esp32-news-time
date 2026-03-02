#pragma once
#include <stdint.h>
#include <stdbool.h>

void fb_draw_char5x7(uint8_t *fb, int x, int y, char c, bool on);
void fb_draw_text5x7(uint8_t *fb, int x, int y, const char *s, bool on);

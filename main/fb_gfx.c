#include "fb_gfx.h"
#include <string.h>

void fb_set_pixel(uint8_t *fb, int x, int y, bool on)
{
    if (x < 0 || x >= OLED_W || y < 0 || y >= OLED_H) return;

    int page = y >> 3;
    int bit  = y & 7;
    int idx  = page * OLED_W + x;

    if (on) fb[idx] |=  (1u << bit);
    else    fb[idx] &= ~(1u << bit);
}

void fb_clear(uint8_t *fb)
{
    memset(fb, 0x00, OLED_W * OLED_H / 8);
}

void fb_draw_rect(uint8_t *fb, int x0, int y0, int x1, int y1, bool on, bool filled)
{
    if (x0 > x1) { int t=x0; x0=x1; x1=t; }
    if (y0 > y1) { int t=y0; y0=y1; y1=t; }

    if (filled) {
        for (int y=y0; y<=y1; y++)
            for (int x=x0; x<=x1; x++)
                fb_set_pixel(fb, x, y, on);
    } else {
        for (int x=x0; x<=x1; x++) {
            fb_set_pixel(fb, x, y0, on);
            fb_set_pixel(fb, x, y1, on);
        }
        for (int y=y0; y<=y1; y++) {
            fb_set_pixel(fb, x0, y, on);
            fb_set_pixel(fb, x1, y, on);
        }
    }
}

void fb_draw_line(uint8_t *fb, int x0, int y0, int x1, int y1, bool on)
{
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = (y1 > y0) ? (y0 - y1) : (y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (1) {
        fb_set_pixel(fb, x0, y0, on);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

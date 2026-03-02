#include "font5x7.h"
#include "fb_gfx.h"

static const uint8_t FONT5x7_R[5] = {0x7F, 0x09, 0x19, 0x29, 0x46};
static const uint8_t FONT5x7_S[5] = {0x46, 0x49, 0x49, 0x49, 0x31};
static const uint8_t FONT5x7_W[5] = {0x7F, 0x20, 0x18, 0x20, 0x7F};
static const uint8_t FONT5x7_i[5] = {0x00, 0x44, 0x7D, 0x40, 0x00};
static const uint8_t FONT5x7_F[5] = {0x7F, 0x09, 0x09, 0x09, 0x01};
static const uint8_t FONT5x7_O[5] = {0x3E, 0x41, 0x41, 0x41, 0x3E};
static const uint8_t FONT5x7_K[5] = {0x7F, 0x08, 0x14, 0x22, 0x41};
static const uint8_t FONT5x7_H[5] = {0x7F, 0x08, 0x08, 0x08, 0x7F};
static const uint8_t FONT5x7_E[5] = {0x7F, 0x49, 0x49, 0x49, 0x41};
static const uint8_t FONT5x7_L[5] = {0x7F, 0x40, 0x40, 0x40, 0x40};

static const uint8_t FONT5x7_SPC[5] = {0x00, 0x00, 0x00, 0x00, 0x00};

static const uint8_t* glyph5x7(char c)
{
    switch (c) {
        case 'H': return FONT5x7_H;
        case 'E': return FONT5x7_E;
        case 'L': return FONT5x7_L;
        case 'O': return FONT5x7_O;
        case ' ': return FONT5x7_SPC;

        case 'R': return FONT5x7_R;
        case 'S': return FONT5x7_S;
        case 'W': return FONT5x7_W;
        case 'i': return FONT5x7_i;
        case 'F': return FONT5x7_F;
        case 'K': return FONT5x7_K;

        default:  return FONT5x7_SPC;
    }
}

void fb_draw_char5x7(uint8_t *fb, int x, int y, char c, bool on)
{
    const uint8_t *g = glyph5x7(c);
    for (int col = 0; col < 5; col++) {
        uint8_t bits = g[col];
        for (int row = 0; row < 7; row++) {
            if ((bits >> row) & 1) fb_set_pixel(fb, x + col, y + row, on);
        }
    }
}

void fb_draw_text5x7(uint8_t *fb, int x, int y, const char *s, bool on)
{
    int cx = x;
    while (*s) {
        fb_draw_char5x7(fb, cx, y, *s++, on);
        cx += 6;
        if (cx > OLED_W - 6) break;
    }
}

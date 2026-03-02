#include "oled_ui.h"

#include <string.h>
#include "fb_gfx.h"
#include "font5x7.h"

void oled_ui_draw_headline(esp_lcd_panel_handle_t panel, uint8_t *fb, const app_state_t *state)
{
    fb_clear(fb);
    fb_draw_rect(fb, 0, 0, OLED_W - 1, OLED_H - 1, true, false);

    fb_draw_text5x7(fb, 2, 2, state->got_ip ? "WiFi:OK" : "WiFi:...", true);

    // ASCII-only fallback: всё не-ASCII -> '?'
    char ascii[200];
    size_t j = 0;
    for (size_t i = 0; state->headline[i] && j < sizeof(ascii) - 1; i++) {
        unsigned char ch = (unsigned char)state->headline[i];
        ascii[j++] = (ch >= 32 && ch <= 126) ? (char)ch : '?';
    }
    ascii[j] = 0;

    fb_draw_text5x7(fb, 2, 14, "RSS:", true);
    fb_draw_text5x7(fb, 2, 24, ascii, true);

    esp_lcd_panel_draw_bitmap(panel, 0, 0, OLED_W, OLED_H, fb);
}

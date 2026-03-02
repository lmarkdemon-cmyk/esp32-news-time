#pragma once
#include <stdint.h>

#include "esp_lcd_panel_ops.h"
#include "app_state.h"

void oled_ui_draw_headline(esp_lcd_panel_handle_t panel, uint8_t *fb, const app_state_t *state);

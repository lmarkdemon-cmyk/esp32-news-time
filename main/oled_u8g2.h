#pragma once
#include <stdbool.h>
#include "driver/i2c_master.h"
#include "u8g2.h"

typedef struct {
    u8g2_t u8g2;
    i2c_master_dev_handle_t dev;
} oled_u8g2_t;

// addr обычно 0x3C
bool oled_u8g2_init(oled_u8g2_t *o,
                   i2c_master_bus_handle_t bus,
                   uint8_t i2c_addr);

void oled_u8g2_draw_headline(oled_u8g2_t *o,
                             bool wifi_ok,
                             const char *headline_utf8,
                             int *scroll_x);   // можешь передавать NULL если скролл не нужен
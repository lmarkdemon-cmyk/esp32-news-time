#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "pcf8574.h"

typedef struct {
    pcf8574_t pcf;
    uint8_t out;          // current PCF output latch
    uint8_t backlight;    // 0/1

    // bit masks (PCF8574 pins) for LCD lines
    uint8_t m_rs;
    uint8_t m_rw; // can be 0 if RW tied to GND
    uint8_t m_e;
    uint8_t m_bl;
    uint8_t m_d4;
    uint8_t m_d5;
    uint8_t m_d6;
    uint8_t m_d7;
} lcd_pcf8574_t;

// Typical "backpack" mapping:
// P0=RS, P1=RW, P2=E, P3=BL, P4=D4, P5=D5, P6=D6, P7=D7
static inline void lcd_pcf8574_set_default_mapping(lcd_pcf8574_t *lcd)
{
    lcd->m_rs = (1<<0);  // P0
    lcd->m_e  = (1<<1);  // P1
    lcd->m_d4 = (1<<2);  // P2
    lcd->m_d5 = (1<<3);  // P3
    lcd->m_d6 = (1<<4);  // P4
    lcd->m_d7 = (1<<5);  // P5

    lcd->m_rw = 0;       // RW не используем (RW на GND)
    lcd->m_bl = 0;       // подсветки нет
}

esp_err_t lcd_pcf8574_init(lcd_pcf8574_t *lcd,
                           i2c_master_bus_handle_t bus,
                           uint8_t i2c_addr,
                           uint32_t scl_speed_hz,
                           bool rw_is_used);

esp_err_t lcd_pcf8574_backlight(lcd_pcf8574_t *lcd, bool on);
esp_err_t lcd_pcf8574_clear(lcd_pcf8574_t *lcd);
esp_err_t lcd_pcf8574_home(lcd_pcf8574_t *lcd);
esp_err_t lcd_pcf8574_goto(lcd_pcf8574_t *lcd, uint8_t col, uint8_t row);
esp_err_t lcd_pcf8574_puts(lcd_pcf8574_t *lcd, const char *s);
esp_err_t lcd_pcf8574_write_char(lcd_pcf8574_t *lcd, char c);

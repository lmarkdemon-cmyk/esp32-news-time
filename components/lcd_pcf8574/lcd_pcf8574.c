#include "lcd_pcf8574.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_rom_sys.h"   // esp_rom_delay_us()

static esp_err_t lcd_flush(lcd_pcf8574_t *lcd)
{
    uint8_t v = lcd->out | (lcd->backlight ? lcd->m_bl : 0);
    return pcf8574_write(&lcd->pcf, v);
}

static esp_err_t lcd_pulse_e(lcd_pcf8574_t *lcd)
{
    // E=1
    lcd->out |= lcd->m_e;
    esp_err_t e1 = lcd_flush(lcd);
    esp_rom_delay_us(1);

    // E=0
    lcd->out &= (uint8_t)~lcd->m_e;
    esp_err_t e0 = lcd_flush(lcd);
    esp_rom_delay_us(50); // typical data/command settle

    return (e1 == ESP_OK) ? e0 : e1;
}

static void lcd_set_data_nibble(lcd_pcf8574_t *lcd, uint8_t nibble /* low 4 bits */)
{
    // clear D4..D7
    lcd->out &= (uint8_t)~(lcd->m_d4 | lcd->m_d5 | lcd->m_d6 | lcd->m_d7);

    if (nibble & 0x01) lcd->out |= lcd->m_d4;
    if (nibble & 0x02) lcd->out |= lcd->m_d5;
    if (nibble & 0x04) lcd->out |= lcd->m_d6;
    if (nibble & 0x08) lcd->out |= lcd->m_d7;
}

static esp_err_t lcd_send_nibble(lcd_pcf8574_t *lcd, uint8_t nibble, bool rs)
{
    if (rs) lcd->out |= lcd->m_rs;
    else    lcd->out &= (uint8_t)~lcd->m_rs;

    // RW is write-only in this driver
    if (lcd->m_rw) lcd->out &= (uint8_t)~lcd->m_rw;

    lcd_set_data_nibble(lcd, nibble);
    esp_err_t wr = lcd_flush(lcd);
    if (wr != ESP_OK) return wr;

    return lcd_pulse_e(lcd);
}

static esp_err_t lcd_send_byte(lcd_pcf8574_t *lcd, uint8_t byte, bool rs)
{
    // high nibble then low nibble
    esp_err_t e1 = lcd_send_nibble(lcd, (byte >> 4) & 0x0F, rs);
    if (e1 != ESP_OK) return e1;
    return lcd_send_nibble(lcd, byte & 0x0F, rs);
}

static esp_err_t lcd_cmd(lcd_pcf8574_t *lcd, uint8_t cmd)
{
    esp_err_t e = lcd_send_byte(lcd, cmd, false);
    // long commands
    if (cmd == 0x01 || cmd == 0x02) vTaskDelay(pdMS_TO_TICKS(2));
    return e;
}

esp_err_t lcd_pcf8574_backlight(lcd_pcf8574_t *lcd, bool on)
{
    if (!lcd) return ESP_ERR_INVALID_ARG;
    lcd->backlight = on ? 1 : 0;
    return lcd_flush(lcd);
}

esp_err_t lcd_pcf8574_init(lcd_pcf8574_t *lcd,
                           i2c_master_bus_handle_t bus,
                           uint8_t i2c_addr,
                           uint32_t scl_speed_hz,
                           bool rw_is_used)
{
    if (!lcd) return ESP_ERR_INVALID_ARG;

    lcd_pcf8574_set_default_mapping(lcd);

    if (!rw_is_used) lcd->m_rw = 0;

    lcd->out = 0;
    lcd->backlight = 1;

    esp_err_t e = pcf8574_init(&lcd->pcf, bus, i2c_addr, scl_speed_hz);
    if (e != ESP_OK) return e;

    e = lcd_flush(lcd);
    if (e != ESP_OK) return e;

    vTaskDelay(pdMS_TO_TICKS(50)); // power-on wait

    // HD44780 4-bit init sequence
    e = lcd_send_nibble(lcd, 0x03, false); if (e != ESP_OK) return e;
    vTaskDelay(pdMS_TO_TICKS(5));
    e = lcd_send_nibble(lcd, 0x03, false); if (e != ESP_OK) return e;
    esp_rom_delay_us(150);
    e = lcd_send_nibble(lcd, 0x03, false); if (e != ESP_OK) return e;
    esp_rom_delay_us(150);
    e = lcd_send_nibble(lcd, 0x02, false); if (e != ESP_OK) return e; // set 4-bit mode

    e = lcd_cmd(lcd, 0x28); if (e != ESP_OK) return e; // 4-bit, 2-line, 5x8
    e = lcd_cmd(lcd, 0x08); if (e != ESP_OK) return e; // display off
    e = lcd_cmd(lcd, 0x01); if (e != ESP_OK) return e; // clear
    e = lcd_cmd(lcd, 0x06); if (e != ESP_OK) return e; // entry mode
    e = lcd_cmd(lcd, 0x0C); if (e != ESP_OK) return e; // display on, cursor off

    return lcd_pcf8574_backlight(lcd, true);
}

esp_err_t lcd_pcf8574_clear(lcd_pcf8574_t *lcd) { return lcd_cmd(lcd, 0x01); }
esp_err_t lcd_pcf8574_home (lcd_pcf8574_t *lcd) { return lcd_cmd(lcd, 0x02); }

esp_err_t lcd_pcf8574_goto(lcd_pcf8574_t *lcd, uint8_t col, uint8_t row)
{
    static const uint8_t row_offsets[] = {0x00, 0x40, 0x14, 0x54};
    if (row > 3) row = 0;
    return lcd_cmd(lcd, (uint8_t)(0x80 | (col + row_offsets[row])));
}

esp_err_t lcd_pcf8574_write_char(lcd_pcf8574_t *lcd, char c)
{
    return lcd_send_byte(lcd, (uint8_t)c, true);
}

esp_err_t lcd_pcf8574_puts(lcd_pcf8574_t *lcd, const char *s)
{
    if (!lcd || !s) return ESP_ERR_INVALID_ARG;
    while (*s) {
        esp_err_t e = lcd_pcf8574_write_char(lcd, *s++);
        if (e != ESP_OK) return e;
    }
    return ESP_OK;
}

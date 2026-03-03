#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"
#include "oled_u8g2.h"
#include "driver/i2c_master.h"
#include "soc/soc_caps.h"   // SOC_I2C_NUM

#include "app_state.h"
#include "wifi_mgr.h"
#include "rss_client.h"
#include "lcd_pcf8574.h"

#define WIFI_SSID "GTLab"
#define WIFI_PASS "GTLab2020"

static const char *TAG = "APP";

void app_main(void)
{
    app_state_t state;
    app_state_init(&state);

    // Сначала диагностика I2C (чтобы лог не тонул в Wi-Fi и чтобы падение было видно сразу)
    ESP_LOGI(TAG, "SOC_I2C_NUM=%d", SOC_I2C_NUM);

    // --- I2C bus for OLED (GPIO4/5) ---
    i2c_master_bus_handle_t bus_oled = NULL;
    i2c_master_bus_config_t bus_oled_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = 4,
        .scl_io_num = 5,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    esp_err_t e = i2c_new_master_bus(&bus_oled_cfg, &bus_oled);
    ESP_LOGI(TAG, "bus_oled create: %s (0x%x) handle=%p", esp_err_to_name(e), e, bus_oled);
    ESP_ERROR_CHECK(e);

    // --- I2C bus for LCD (GPIO17/18) ---
    // Важно: второй порт I2C существует только если SOC_I2C_NUM >= 2
    i2c_master_bus_handle_t bus_lcd = NULL;
    i2c_master_bus_config_t bus_lcd_cfg = {
        .i2c_port = I2C_NUM_1,
        .sda_io_num = 8,
        .scl_io_num = 9,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    e = i2c_new_master_bus(&bus_lcd_cfg, &bus_lcd);
    ESP_LOGI(TAG, "bus_lcd  create: %s (0x%x) handle=%p", esp_err_to_name(e), e, bus_lcd);
    ESP_ERROR_CHECK(e);
	
	for (int addr = 0x08; addr <= 0x77; ++addr) {
	    esp_err_t pe = i2c_master_probe(bus_lcd, addr, 50); // 50 ms
	    if (pe == ESP_OK) {
	        ESP_LOGI(TAG, "I2C device found at 0x%02X", addr);
	    }
	}

    // --- OLED init on its bus ---
    oled_u8g2_t oled;
    ESP_ERROR_CHECK(oled_u8g2_init(&oled, bus_oled, 0x3C) ? ESP_OK : ESP_FAIL);

    // --- LCD init on its bus ---
    lcd_pcf8574_t lcd;
    e = lcd_pcf8574_init(&lcd, bus_lcd, 0x20, 100000, false);
    ESP_LOGI(TAG, "lcd init: %s (0x%x)", esp_err_to_name(e), e);
    ESP_ERROR_CHECK(e);

    ESP_ERROR_CHECK(lcd_pcf8574_clear(&lcd));
    ESP_ERROR_CHECK(lcd_pcf8574_goto(&lcd, 0, 0));
    ESP_ERROR_CHECK(lcd_pcf8574_puts(&lcd, "IP:"));

    // Теперь запускаем Wi-Fi (после I2C init)
    ESP_ERROR_CHECK(wifi_mgr_init_sta(&state, WIFI_SSID, WIFI_PASS));
    rss_client_start_when_ip(&state);

    static int g_scroll_x = 2;
    while (1) {
        oled_u8g2_draw_headline(&oled, state.got_ip, state.headline, &g_scroll_x);

        ESP_ERROR_CHECK(lcd_pcf8574_goto(&lcd, 0, 1));
        // добиваем пробелами, чтобы не оставались хвосты старого текста
        ESP_ERROR_CHECK(lcd_pcf8574_puts(&lcd, state.got_ip ? "OK  " : "WAIT"));

        vTaskDelay(pdMS_TO_TICKS(80));
    }
}
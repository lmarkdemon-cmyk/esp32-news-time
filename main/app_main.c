#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"

#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_sh1106.h"

#include "app_state.h"
#include "wifi_mgr.h"
#include "rss_client.h"
#include "oled_ui.h"
#include "fb_gfx.h"

#define WIFI_SSID "GTLab"
#define WIFI_PASS "GTLab2020"

#define I2C_PORT        I2C_NUM_0
#define I2C_SDA_GPIO    4
#define I2C_SCL_GPIO    5
#define OLED_ADDR       0x3C

static const char *TAG = "APP";

void app_main(void)
{
    app_state_t state;
    app_state_init(&state);

    ESP_ERROR_CHECK(wifi_mgr_init_sta(&state, WIFI_SSID, WIFI_PASS));
    rss_client_start_when_ip(&state);

    // --- I2C bus ---
    i2c_master_bus_handle_t bus = NULL;
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_PORT,
        .sda_io_num = I2C_SDA_GPIO,
        .scl_io_num = I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));

    // --- panel IO ---
    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = OLED_ADDR,
        .scl_speed_hz = 100000,
        .control_phase_bytes = 1,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .dc_bit_offset = 6,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(bus, &io_cfg, &io));

    // --- SH1106 panel ---
    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_panel_dev_config_t panel_cfg = {
        .bits_per_pixel = 1,
        .reset_gpio_num = -1,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_sh1106(io, &panel_cfg, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

    static uint8_t fb[OLED_W * OLED_H / 8];

    // быстрый тест (крест)
    fb_clear(fb);
    fb_draw_rect(fb, 0, 0, OLED_W - 1, OLED_H - 1, true, false);
    fb_draw_line(fb, 0, 0, OLED_W - 1, OLED_H - 1, true);
    fb_draw_line(fb, 0, OLED_H - 1, OLED_W - 1, 0, true);
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, 0, OLED_W, OLED_H, fb));
    vTaskDelay(pdMS_TO_TICKS(500));

    ESP_LOGI(TAG, "Loop...");
    while (1) {
        oled_ui_draw_headline(panel, fb, &state);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

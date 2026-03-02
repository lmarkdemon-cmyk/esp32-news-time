#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"
#include "oled_u8g2.h"

#include "driver/i2c_master.h"

#include "app_state.h"
#include "wifi_mgr.h"
#include "rss_client.h"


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

	oled_u8g2_t oled;
	ESP_ERROR_CHECK(oled_u8g2_init(&oled, bus, OLED_ADDR) ? ESP_OK : ESP_FAIL);

	static int g_scroll_x = 2;
	while (1) {
		char local[HEADLINE_MAX];
		strncpy(local, state.headline, sizeof(local));
		local[sizeof(local)-1] = 0;
	    oled_u8g2_draw_headline(&oled, state.got_ip, state.headline, &g_scroll_x);
	    vTaskDelay(pdMS_TO_TICKS(80));
	}
}

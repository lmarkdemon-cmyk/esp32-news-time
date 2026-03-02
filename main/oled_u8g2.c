#include "oled_u8g2.h"

#include <string.h>

#include "esp_log.h"
#include "esp_rom_sys.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"

#include "u8g2.h"
#include "u8x8.h"

static const char *TAG = "OLED_U8G2";

// один дисплей -> один глобальный контекст
static oled_u8g2_t *g_oled = NULL;
static uint8_t u8x8_byte_esp32_i2c(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr)
{
    (void)u8x8;

    oled_u8g2_t *o = g_oled;
    if (!o) return 0;

    // буфер одной I2C-транзакции
    static uint8_t txbuf[256];
    static size_t  txlen = 0;

    switch (msg) {
    case U8X8_MSG_BYTE_INIT:
        return 1;

    case U8X8_MSG_BYTE_START_TRANSFER:
        txlen = 0;
        return 1;

    case U8X8_MSG_BYTE_SEND: {
        if (arg_int <= 0) return 1; // иногда приходит 0
        const uint8_t *p = (const uint8_t*)arg_ptr;

        // защита от переполнения (u8g2 обычно шлёт небольшими пачками)
        size_t n = (size_t)arg_int;
        if (txlen + n > sizeof(txbuf)) n = sizeof(txbuf) - txlen;
        if (n > 0) {
            memcpy(&txbuf[txlen], p, n);
            txlen += n;
        }
        return 1;
    }

    case U8X8_MSG_BYTE_END_TRANSFER: {
        if (txlen == 0) return 1;
        esp_err_t err = i2c_master_transmit(o->dev, txbuf, txlen, 1000);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "i2c_master_transmit failed: %s (len=%u)",
                     esp_err_to_name(err), (unsigned)txlen);
            return 0;
        }
        return 1;
    }

    default:
        return 0;
    }
}

static uint8_t u8x8_gpio_and_delay_esp32(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr)
{
    (void)u8x8; (void)arg_ptr;

    switch (msg) {
    case U8X8_MSG_DELAY_MILLI:
        vTaskDelay(pdMS_TO_TICKS(arg_int));
        return 1;

    case U8X8_MSG_DELAY_10MICRO:
        esp_rom_delay_us(10 * arg_int);
        return 1;

    default:
        return 1;
    }
}

bool oled_u8g2_init(oled_u8g2_t *o, i2c_master_bus_handle_t bus, uint8_t i2c_addr)
{
    if (!o || !bus) return false;
    memset(o, 0, sizeof(*o));

    // назначаем глобальный контекст ДО InitDisplay (init будет слать команды)
    g_oled = o;

	i2c_device_config_t dev_cfg = {
	    .dev_addr_length = I2C_ADDR_BIT_LEN_7,
	    .device_address  = i2c_addr,
	    .scl_speed_hz    = 400000,
	};
	ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dev_cfg, &o->dev));

	u8g2_Setup_sh1106_i2c_128x64_noname_f(
	    &o->u8g2,
	    U8G2_R0,
	    u8x8_byte_esp32_i2c,
	    u8x8_gpio_and_delay_esp32
	);

    u8g2_InitDisplay(&o->u8g2);
    u8g2_SetPowerSave(&o->u8g2, 0);

    u8g2_SetFont(&o->u8g2, u8g2_font_unifont_t_cyrillic);

    return true;
}

void oled_u8g2_draw_headline(oled_u8g2_t *o, bool wifi_ok, const char *headline_utf8, int *scroll_x)
{
    if (!o) return;
    if (!headline_utf8) headline_utf8 = "";

    u8g2_ClearBuffer(&o->u8g2);

    u8g2_DrawFrame(&o->u8g2, 0, 0, 128, 64);
    u8g2_DrawUTF8(&o->u8g2, 2, 12, wifi_ok ? "WiFi: OK" : "WiFi: ...");

    const int y = 32;
    int w = u8g2_GetUTF8Width(&o->u8g2, headline_utf8);

    int x = 2;
    if (scroll_x) {
        if (w > 124) {
            x = *scroll_x;
            *scroll_x -= 1;
            if (*scroll_x < -w) *scroll_x = 124;
        } else {
            *scroll_x = 2;
        }
    }

    u8g2_DrawUTF8(&o->u8g2, x, y, headline_utf8);

    u8g2_SendBuffer(&o->u8g2);
}
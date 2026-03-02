#include <string.h>
#include <stdio.h>
#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"

#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_sh1106.h"
#include <strings.h>
	
#include "esp_http_client.h"
#include "esp_crt_bundle.h"

#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_wifi.h"

#define WIFI_SSID "GTLab"
#define WIFI_PASS "GTLab2020"

static const char *WIFI_TAG = "wifi";

static char g_headline[256] = "Connecting...";
static volatile bool g_headline_ready = false;
static volatile bool g_got_ip = false;
static TaskHandle_t g_net_task = NULL;

// ---- forward declarations ----
static void rss_task(void *arg);


static esp_err_t http_get_to_buf(const char *url, char *buf, size_t buf_sz);
static bool extract_first_item_title(const char *xml, char *out, size_t out_sz);

#define I2C_PORT        I2C_NUM_0
#define I2C_SDA_GPIO    4
#define I2C_SCL_GPIO    5
#define OLED_ADDR       0x3C

#define OLED_W 128
#define OLED_H 64

static const char *TAG = "OLED_DRAW";






static const char *NETTAG = "NETTEST";


static void net_start_task(void *arg)
{
    // ждём IP
    while (!g_got_ip) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }



    // и только потом запускаем RSS
    xTaskCreate(rss_task, "rss", 8192, NULL, 5, NULL);

    vTaskDelete(NULL);
}



typedef struct {
    char *buf;
    int  cap;
    int  len;
} recv_ctx_t;

typedef struct {
    char *buf;
    int  cap;
    int  len;
    bool is_gzip;
    int  status;
    char location[192];
} http_collect_t;


#include <strings.h>   // strcasecmp/strncasecmp

static esp_err_t http_evt(esp_http_client_event_t *evt)
{
    http_collect_t *ctx = (http_collect_t*)evt->user_data;
    if (!ctx) return ESP_OK;

    switch (evt->event_id) {

    case HTTP_EVENT_ON_HEADER: {
        const char *k = evt->header_key;
        const char *v = evt->header_value;
        if (!k || !v) break;

        // Content-Encoding: gzip
        if (strcasecmp(k, "Content-Encoding") == 0) {
            if (strncasecmp(v, "gzip", 4) == 0) {
                ctx->is_gzip = true;
            }
        }

        // Location: ...
        if (strcasecmp(k, "Location") == 0) {
            // v — NUL-terminated, но копируем безопасно
            size_t n = strlen(v);
            if (n >= sizeof(ctx->location)) n = sizeof(ctx->location) - 1;
            memcpy(ctx->location, v, n);
            ctx->location[n] = 0;
        }
        break;
    }

    case HTTP_EVENT_ON_DATA:
        if (evt->data && evt->data_len > 0) {
            int copy = evt->data_len;
            if (ctx->len + copy > ctx->cap - 1) copy = (ctx->cap - 1) - ctx->len;
            if (copy > 0) {
                memcpy(ctx->buf + ctx->len, evt->data, copy);
                ctx->len += copy;
                ctx->buf[ctx->len] = 0;
            }
        }
        break;

    default:
        break;
    }

    return ESP_OK;
}

/* ----------------- OLED framebuffer helpers ------------------ */
static inline void fb_set_pixel(uint8_t *fb, int x, int y, bool on)
{
    if (x < 0 || x >= OLED_W || y < 0 || y >= OLED_H) return;

    int page = y >> 3;
    int bit  = y & 7;
    int idx  = page * OLED_W + x;

    if (on) fb[idx] |=  (1u << bit);
    else    fb[idx] &= ~(1u << bit);
}

static void fb_clear(uint8_t *fb)
{
    memset(fb, 0x00, OLED_W * OLED_H / 8);
}

static void fb_draw_rect(uint8_t *fb, int x0, int y0, int x1, int y1, bool on, bool filled)
{
    if (x0 > x1) { int t=x0; x0=x1; x1=t; }
    if (y0 > y1) { int t=y0; y0=y1; y1=t; }

    if (filled) {
        for (int y=y0; y<=y1; y++)
            for (int x=x0; x<=x1; x++)
                fb_set_pixel(fb, x, y, on);
    } else {
        for (int x=x0; x<=x1; x++) {
            fb_set_pixel(fb, x, y0, on);
            fb_set_pixel(fb, x, y1, on);
        }
        for (int y=y0; y<=y1; y++) {
            fb_set_pixel(fb, x0, y, on);
            fb_set_pixel(fb, x1, y, on);
        }
    }
}

static void fb_draw_line(uint8_t *fb, int x0, int y0, int x1, int y1, bool on)
{
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = (y1 > y0) ? (y0 - y1) : (y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (1) {
        fb_set_pixel(fb, x0, y0, on);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void fb_draw_checker(uint8_t *fb, int step)
{
    for (int y=0; y<OLED_H; y++) {
        for (int x=0; x<OLED_W; x++) {
            bool on = ((x/step + y/step) & 1) == 0;
            fb_set_pixel(fb, x, y, on);
        }
    }
}

// ----- Tiny 5x7 font (ASCII 32..127), but we implement a minimal subset via a small table ----
// Чтобы не тащить огромную таблицу, сделаем “маленькую”: буквы/цифры/пробел/двоеточие/дефис/точка
// Формат: 5 колонок, младший бит = верх пикселя.


static const uint8_t FONT5x7_R[5] = {0x7F, 0x09, 0x19, 0x29, 0x46};
static const uint8_t FONT5x7_S[5] = {0x46, 0x49, 0x49, 0x49, 0x31};
static const uint8_t FONT5x7_W[5] = {0x7F, 0x20, 0x18, 0x20, 0x7F};
static const uint8_t FONT5x7_i[5] = {0x00, 0x44, 0x7D, 0x40, 0x00};
static const uint8_t FONT5x7_F[5] = {0x7F, 0x09, 0x09, 0x09, 0x01};
static const uint8_t FONT5x7_O[5] = {0x3E, 0x41, 0x41, 0x41, 0x3E};
static const uint8_t FONT5x7_K[5] = {0x7F, 0x08, 0x14, 0x22, 0x41};
static const uint8_t FONT5x7_H[5]   = {0x7F, 0x08, 0x08, 0x08, 0x7F};
static const uint8_t FONT5x7_E[5]   = {0x7F, 0x49, 0x49, 0x49, 0x41};
static const uint8_t FONT5x7_L[5]   = {0x7F, 0x40, 0x40, 0x40, 0x40};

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

	    // добавь при желании ':' '-' '.' цифры и т.д.
	    default:  return FONT5x7_SPC;
	}
}

static void fb_draw_char5x7(uint8_t *fb, int x, int y, char c, bool on)
{
    const uint8_t *g = glyph5x7(c);
    for (int col = 0; col < 5; col++) {
        uint8_t bits = g[col];
        for (int row = 0; row < 7; row++) {
            bool pix = (bits >> row) & 1;
            if (pix) fb_set_pixel(fb, x + col, y + row, on);
        }
    }
}

static void fb_draw_text5x7(uint8_t *fb, int x, int y, const char *s, bool on)
{
    int cx = x;
    while (*s) {
        fb_draw_char5x7(fb, cx, y, *s++, on);
        cx += 6; // 5 пикс + 1 пробел
        if (cx > OLED_W - 6) break;
    }
}

static void oled_show_headline(esp_lcd_panel_handle_t panel, uint8_t *fb)
{
    fb_clear(fb);
    fb_draw_rect(fb, 0, 0, OLED_W - 1, OLED_H - 1, true, false);

    // Статус строка
    fb_draw_text5x7(fb, 2, 2, g_got_ip ? "WiFi:OK" : "WiFi:...", true);

    // Заголовок: у тебя там UTF-8 (русский). Этот маленький шрифт ASCII не умеет.
    // Быстрый хак: заменим всё не-ASCII на '?', чтобы хоть что-то двигалось.
    char ascii[200];
    size_t j = 0;
    for (size_t i = 0; g_headline[i] && j < sizeof(ascii) - 1; i++) {
        unsigned char ch = (unsigned char)g_headline[i];
        ascii[j++] = (ch >= 32 && ch <= 126) ? (char)ch : '?';
    }
    ascii[j] = 0;

    fb_draw_text5x7(fb, 2, 14, "RSS:", true);
    fb_draw_text5x7(fb, 2, 24, ascii, true);

    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, 0, OLED_W, OLED_H, fb));
}

/* ----------------- RSS parsing ------------------ */
static bool extract_first_item_title(const char *xml, char *out, size_t out_sz)
{
    const char *p_item = strstr(xml, "<item");
    if (!p_item) p_item = strstr(xml, "<entry");
    if (!p_item) return false;

    const char *p_title = strstr(p_item, "<title");
    if (!p_title) return false;

    const char *gt = strchr(p_title, '>');
    if (!gt) return false;
    gt++;

    const char *end = strstr(gt, "</title>");
    if (!end) return false;

    size_t n = (size_t)(end - gt);
    if (n >= out_sz) n = out_sz - 1;

    memcpy(out, gt, n);
    out[n] = 0;

    char *cdata = strstr(out, "<![CDATA[");
    if (cdata) {
        char *start = cdata + 9;
        char *close = strstr(start, "]]>");
        if (close) {
            *close = 0;
            memmove(out, start, strlen(start) + 1);
        }
    }

    for (char *s = out; *s; s++) {
        if (*s == '\n' || *s == '\r' || *s == '\t') *s = ' ';
    }
    return true;
}

/* ----------------- HTTP GET to buffer ------------------ */
static esp_err_t http_get_to_buf(const char *url, char *buf, size_t buf_sz)
{
    http_collect_t ctx = {
        .buf = buf,
        .cap = (int)buf_sz,
        .len = 0,
        .is_gzip = false,
        .status = 0,
        .location = {0},
    };
    buf[0] = 0;

    esp_http_client_config_t cfg = {
        .url = url,
        .timeout_ms = 25000,
        .disable_auto_redirect = false,
        .event_handler = http_evt,
        .user_data = &ctx,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .user_agent = "esp32s3-oled-rss/1.0",
    };

    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return ESP_FAIL;

    esp_err_t err = esp_http_client_perform(c);
    ctx.status = esp_http_client_get_status_code(c);

    ESP_LOGI("HTTP", "GET %s", url);
    ESP_LOGI("HTTP", "perform=%s status=%d bytes=%d gzip=%d location=%s",
             esp_err_to_name(err), ctx.status, ctx.len, ctx.is_gzip,
             ctx.location[0] ? ctx.location : "-");

    // полезно: effective_url
    char eff_url[160];
    if (esp_http_client_get_url(c, eff_url, sizeof(eff_url)) == ESP_OK) {
        ESP_LOGI("HTTP", "effective_url=%s", eff_url);
    }

    esp_http_client_cleanup(c);

    if (err != ESP_OK) return err;
    if (ctx.status != 200) return ESP_FAIL;

    // ВАЖНО: если gzip, твой XML-парсер НЕ сможет найти <item>
    if (ctx.is_gzip) {
        ESP_LOGW("HTTP", "Response is gzip-compressed. XML parser will fail without gunzip.");
        return ESP_ERR_INVALID_RESPONSE;
    }

    return ESP_OK;
}

/* ----------------- RSS task ------------------ */
static void rss_task(void *arg)
{
    const char *RSS_URL = "https://habr.com/ru/rss/all/all/?fl=ru";
    static char xml[16384];

    while (1) {
        esp_err_t err = http_get_to_buf(RSS_URL, xml, sizeof(xml));

        if (err == ESP_ERR_INVALID_RESPONSE) {
            strncpy(g_headline, "RSS: gzip (need gunzip)", sizeof(g_headline));
            g_headline[sizeof(g_headline)-1] = 0;
            ESP_LOGW(TAG, "%s", g_headline);

        } else if (err == ESP_OK) {
            char title[200];
            if (extract_first_item_title(xml, title, sizeof(title))) {
                strncpy(g_headline, title, sizeof(g_headline));
                g_headline[sizeof(g_headline)-1] = 0;
                g_headline_ready = true;
                ESP_LOGI(TAG, "RSS: %s", g_headline);
            } else {
                strncpy(g_headline, "RSS parsed: no <title>", sizeof(g_headline));
                g_headline[sizeof(g_headline)-1] = 0;
                ESP_LOGW(TAG, "%s", g_headline);
            }

        } else {
            strncpy(g_headline, "RSS download failed", sizeof(g_headline));
            g_headline[sizeof(g_headline)-1] = 0;
            ESP_LOGE(TAG, "%s (%s)", g_headline, esp_err_to_name(err));
        }

        vTaskDelay(pdMS_TO_TICKS(60 * 1000));
    }
}

/* ----------------- Wi-Fi ------------------ */
static void wifi_event_handler(void *arg,
                               esp_event_base_t event_base,
                               int32_t event_id,
                               void *event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
        case WIFI_EVENT_STA_START:
            ESP_LOGI(WIFI_TAG, "WiFi started, connecting...");
            esp_wifi_connect();
            break;
        case WIFI_EVENT_STA_DISCONNECTED:
            ESP_LOGW(WIFI_TAG, "Disconnected, retry...");
            esp_wifi_connect();
            break;
        default:
            break;
        }
        return;
    }

    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(WIFI_TAG, "Got IP: " IPSTR, IP2STR(&e->ip_info.ip));

        g_got_ip = true;

        static bool started = false;
        if (!started) {
            started = true;
            xTaskCreate(net_start_task, "net_start", 4096, NULL, 6, &g_net_task);
        }
        return;
    }
}

static void wifi_init_sta(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    wifi_config_t wifi_config = { 0 };
    strncpy((char *)wifi_config.sta.ssid, WIFI_SSID, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, WIFI_PASS, sizeof(wifi_config.sta.password));

    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    // чтобы запросы RSS были стабильнее (меньше задержек/потерь)
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
}

/* ----------------- main ------------------ */
void app_main(void)
{
    wifi_init_sta();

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

    // быстрый тест
    fb_clear(fb);
    fb_draw_rect(fb, 0, 0, OLED_W-1, OLED_H-1, true, false);
    fb_draw_line(fb, 0, 0, OLED_W-1, OLED_H-1, true);
    fb_draw_line(fb, 0, OLED_H-1, OLED_W-1, 0, true);
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, 0, OLED_W, OLED_H, fb));
    vTaskDelay(pdMS_TO_TICKS(500));

    // дальше — пока просто живём. Следующий шаг: вывести g_headline на OLED.
    while (1) {
        // пока оставим шахматку, чтобы видеть что экран живой
		oled_show_headline(panel, fb);
		vTaskDelay(pdMS_TO_TICKS(500));
    }
}



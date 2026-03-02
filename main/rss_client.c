#include "rss_client.h"

#include <string.h>
#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "http_collect.h"

static const char *TAG = "RSS";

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

static void rss_task(void *arg)
{
    app_state_t *state = (app_state_t*)arg;
    const char *RSS_URL = "https://habr.com/ru/rss/all/all/?fl=ru";
    static char xml[16384];

    while (1) {
        esp_err_t err = http_get_to_buf(RSS_URL, xml, sizeof(xml));

        if (err == ESP_ERR_INVALID_RESPONSE) {
            app_state_set_headline(state, "RSS: gzip (need gunzip)");
            ESP_LOGW(TAG, "%s", state->headline);

        } else if (err == ESP_OK) {
            char title[200];
            if (extract_first_item_title(xml, title, sizeof(title))) {
                app_state_set_headline(state, title);
                ESP_LOGI(TAG, "RSS: %s", state->headline);
            } else {
                app_state_set_headline(state, "RSS parsed: no <title>");
                ESP_LOGW(TAG, "%s", state->headline);
            }

        } else {
            app_state_set_headline(state, "RSS download failed");
            ESP_LOGE(TAG, "%s (%s)", state->headline, esp_err_to_name(err));
        }

        vTaskDelay(pdMS_TO_TICKS(60 * 1000));
    }
}

static void net_start_task(void *arg)
{
    app_state_t *state = (app_state_t*)arg;

    while (!state->got_ip) vTaskDelay(pdMS_TO_TICKS(50));

    xTaskCreate(rss_task, "rss", 8192, state, 5, NULL);
    vTaskDelete(NULL);
}

void rss_client_start_when_ip(app_state_t *state)
{
    xTaskCreate(net_start_task, "net_start", 4096, state, 6, NULL);
}

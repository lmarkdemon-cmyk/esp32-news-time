#include "http_collect.h"

#include <string.h>
#include <strings.h>

#include "esp_log.h"
#include "esp_crt_bundle.h"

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
            if (strncasecmp(v, "gzip", 4) == 0) ctx->is_gzip = true;
        }

        // Location: ...
        if (strcasecmp(k, "Location") == 0) {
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

esp_err_t http_get_to_buf(const char *url, char *buf, size_t buf_sz)
{
    static const char *HT = "HTTP";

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

    ESP_LOGI(HT, "GET %s", url);
    ESP_LOGI(HT, "perform=%s status=%d bytes=%d gzip=%d location=%s",
             esp_err_to_name(err), ctx.status, ctx.len, ctx.is_gzip,
             ctx.location[0] ? ctx.location : "-");

    // полезно: effective_url
    char eff_url[160];
    if (esp_http_client_get_url(c, eff_url, sizeof(eff_url)) == ESP_OK) {
        ESP_LOGI(HT, "effective_url=%s", eff_url);
    }

    esp_http_client_cleanup(c);

    if (err != ESP_OK) return err;
    if (ctx.status != 200) return ESP_FAIL;

    // если gzip, XML-парсер не сможет найти <item>
    if (ctx.is_gzip) {
        ESP_LOGW(HT, "Response is gzip-compressed. Need gunzip before XML parsing.");
        return ESP_ERR_INVALID_RESPONSE;
    }

    return ESP_OK;
}

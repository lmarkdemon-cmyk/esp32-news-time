#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "esp_http_client.h"

typedef struct {
    char *buf;
    int  cap;
    int  len;
    bool is_gzip;
    int  status;
    char location[192];
} http_collect_t;

esp_err_t http_get_to_buf(const char *url, char *buf, size_t buf_sz);

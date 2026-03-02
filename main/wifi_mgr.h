#pragma once
#include "esp_err.h"
#include "app_state.h"

esp_err_t wifi_mgr_init_sta(app_state_t *state, const char *ssid, const char *pass);

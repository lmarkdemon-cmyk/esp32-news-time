#pragma once
#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

typedef struct {
    i2c_master_dev_handle_t dev;
} pcf8574_t;

esp_err_t pcf8574_init(pcf8574_t *pcf,
                       i2c_master_bus_handle_t bus,
                       uint8_t i2c_addr,
                       uint32_t scl_speed_hz);

esp_err_t pcf8574_write(pcf8574_t *pcf, uint8_t value);

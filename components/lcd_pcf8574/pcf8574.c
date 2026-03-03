#include "pcf8574.h"

esp_err_t pcf8574_init(pcf8574_t *pcf,
                       i2c_master_bus_handle_t bus,
                       uint8_t i2c_addr,
                       uint32_t scl_speed_hz)
{
    if (!pcf || !bus) return ESP_ERR_INVALID_ARG;

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = i2c_addr,
        .scl_speed_hz    = scl_speed_hz,
    };

    return i2c_master_bus_add_device(bus, &dev_cfg, &pcf->dev);
}

esp_err_t pcf8574_write(pcf8574_t *pcf, uint8_t value)
{
    if (!pcf || !pcf->dev) return ESP_ERR_INVALID_ARG;
    return i2c_master_transmit(pcf->dev, &value, 1, -1);
}

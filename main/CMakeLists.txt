idf_component_register(
    SRCS
        "i2ctools_example_main.c"
    INCLUDE_DIRS "."

    REQUIRES
        esp_http_client
        esp-tls

    PRIV_REQUIRES
        fatfs
        esp_driver_i2c
        esp_lcd
)
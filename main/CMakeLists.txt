idf_component_register(
    SRCS

        "app_main.c"
        "app_state.c"
        "wifi_mgr.c"
        "http_collect.c"
        "rss_client.c"
        "fb_gfx.c"
        "font5x7.c"
        "oled_ui.c"
        "oled_u8g2.c"
    INCLUDE_DIRS "."

    REQUIRES
        esp_http_client
        esp-tls
        u8g2

    PRIV_REQUIRES
        fatfs
        esp_driver_i2c
        esp_lcd
)
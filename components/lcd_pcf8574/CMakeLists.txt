idf_component_register(
    SRCS "pcf8574.c" "lcd_pcf8574.c"
    INCLUDE_DIRS "include"
    REQUIRES driver freertos
)

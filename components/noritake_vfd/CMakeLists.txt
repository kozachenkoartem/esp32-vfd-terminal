idf_component_register(SRCS "noritake_vfd.c" "noritake_esp32c3.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_driver_gpio esp_driver_uart esp_timer)

idf_component_register(SRCS "main.c" "card.c"
                       INCLUDE_DIRS "." "../boards"
                       REQUIRES photo_core fatfs sdmmc esp_driver_gpio esp_driver_sdmmc esp_psram esp_timer)

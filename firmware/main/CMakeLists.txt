idf_component_register(SRCS "main.c" "card.c" "net.c" "screen.c" "screen_table.c"
                       INCLUDE_DIRS "." "../boards"
                       REQUIRES frame photo_core app_update bootloader_support esp_app_format esp_driver_gpio
                                esp_driver_i2c esp_driver_sdmmc esp_event esp_http_client esp_hw_support esp_lcd
                                esp_netif esp_psram esp_system esp_wifi fatfs mbedtls nvs_flash sdmmc)

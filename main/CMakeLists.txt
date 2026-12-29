idf_component_register(SRCS "wifi.c" "ina226.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_driver_i2c esp_wifi nvs_flash esp_netif esp_event esp_http_server)
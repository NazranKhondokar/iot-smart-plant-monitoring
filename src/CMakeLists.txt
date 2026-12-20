idf_component_register(
    SRCS "main.c" "plant_sensors.c" "plant_control.c" "plant_network.c"
    INCLUDE_DIRS "../include"
    REQUIRES esp_adc esp_driver_gpio esp_driver_i2c esp_timer esp_wifi
             esp_event esp_netif esp_http_server nvs_flash
)

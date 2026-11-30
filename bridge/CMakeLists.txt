idf_component_register(
    SRCS "portula_bridge.c" "portula_codec.c" "portula_a2dp.c" "portula_sink.c"
    INCLUDE_DIRS "include"
    REQUIRES nvs_flash bt esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_timer heap logic probe
)

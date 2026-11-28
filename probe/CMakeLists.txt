idf_component_register(
    SRCS "portula_a1s_pin_probe.c" "portula_aac_heap_probe.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_i2c esp_driver_gpio esp_driver_i2s freertos log heap logic espressif__esp_audio_codec
)

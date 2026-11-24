idf_component_register(
    SRCS "portula_input.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_gpio esp_timer logic
)

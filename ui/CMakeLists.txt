idf_component_register(
    SRCS "portula_ui.c" "portula_panel.c" "portula_font.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_gpio esp_driver_ledc esp_driver_spi esp_lcd esp_timer esp_app_format heap bridge input logic
)

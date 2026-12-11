# ESP32 platform layer: screen, buttons, buzzer, NVS and the game loop.
idf_component_register(SRCS "main.c" "display.c" "keypad.c" "buzzer.c" "storage.c"
                       INCLUDE_DIRS "."
                       REQUIRES courier_core
                       PRIV_REQUIRES esp_lcd esp_driver_gpio esp_driver_ledc
                                     esp_driver_spi esp_timer nvs_flash)

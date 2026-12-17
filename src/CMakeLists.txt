idf_component_register(SRCS "main.cpp" "status_led.c" "usb_audio.c" INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_i2s esp_driver_gpio esp_driver_rmt esp_timer)

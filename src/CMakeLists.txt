idf_component_register(SRCS "main.cpp" "usb_audio.c" INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_i2s esp_driver_gpio esp_timer)

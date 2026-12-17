// ボードごとのピン配置。platformio.ini の build_flags で選ぶ
#pragma once
#include "driver/gpio.h"

#define PIN_BUTTON GPIO_NUM_0          // BOOTボタン、押すとLow (両ボード共通)
#define PIN_LED    GPIO_NUM_21         // 両ボード共通だが、LEDの種類が違う

#if defined(BOARD_XIAO_ESP32S3)
// USB-Cを上にした右列: 5V GND 3V3 D10 D9 D8
#define PIN_LRCK   GPIO_NUM_9          // D10 -> WSEL
#define PIN_DOUT   GPIO_NUM_8          // D9  -> DIN
#define PIN_BCLK   GPIO_NUM_7          // D8  -> BCLK
#define LED_IS_WS2812 0                // 単色、Lowで点灯

#elif defined(BOARD_STAMPS3)
// USB-Cを上にした右列の2.54mm端子: G15 G13 5V GND G9 G7 G5
#define PIN_LRCK   GPIO_NUM_9          // -> WSEL
#define PIN_DOUT   GPIO_NUM_7          // -> DIN
#define PIN_BCLK   GPIO_NUM_5          // -> BCLK
#define LED_IS_WS2812 1
#define PIN_LED_POWER GPIO_NUM_38      // StampS3AはHighでLED電源ON。StampS3ではLCD用で影響なし

#else
#error "ボード未指定: pio run -e xiao_esp32s3 または pio run -e stamps3"
#endif

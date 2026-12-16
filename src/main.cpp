// XIAO ESP32S3: BOOTボタンでミュート切替、ユーザーLEDで状態表示。音声は usb_audio.c
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usb_audio.h"

static constexpr gpio_num_t PIN_BUTTON = GPIO_NUM_0;    // B(BOOT)ボタン、押すとLow
static constexpr gpio_num_t PIN_LED    = GPIO_NUM_21;   // ユーザーLED、Lowで点灯

extern "C" void app_main(void)
{
    gpio_reset_pin(PIN_BUTTON);
    gpio_set_direction(PIN_BUTTON, GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_BUTTON, GPIO_PULLUP_ONLY);
    gpio_reset_pin(PIN_LED);
    gpio_set_level(PIN_LED, 1);
    gpio_set_direction(PIN_LED, GPIO_MODE_OUTPUT);

    usb_audio_start();

    bool mute = false, pressed = false;
    int same = 0;
    for (uint32_t ms = 0;; ms += 10) {
        // 30ms続けて同じ値なら確定 (チャタリング除去)
        const bool now = gpio_get_level(PIN_BUTTON) == 0;
        same = (now != pressed) ? same + 1 : 0;
        if (same >= 3) {
            pressed = now;
            same = 0;
            if (pressed) {
                mute = !mute;
                usb_audio_set_mute(mute);
            }
        }
        // 点灯=受信中 / ゆっくり点滅=マイク待ち / 速い点滅=ミュート
        bool on = true;
        if (mute)                          on = (ms / 100) % 2 == 0;
        else if (!usb_audio_is_streaming()) on = (ms / 500) % 2 == 0;
        gpio_set_level(PIN_LED, on ? 0 : 1);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

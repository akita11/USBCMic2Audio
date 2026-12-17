// BOOTボタンでミュート切替、LEDで状態表示。音声は usb_audio.c、ピン配置は board.h
#include "board.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "status_led.h"
#include "usb_audio.h"

extern "C" void app_main(void)
{
    gpio_reset_pin(PIN_BUTTON);
    gpio_set_direction(PIN_BUTTON, GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_BUTTON, GPIO_PULLUP_ONLY);
    status_led_init();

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
        status_led_update(mute ? LED_MUTED : usb_audio_is_streaming() ? LED_STREAMING : LED_WAITING, ms);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

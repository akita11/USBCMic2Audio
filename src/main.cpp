// M5Unifiedはボタン(G0)とRGB LED(G21)を担当。音声は usb_audio.c が直接I2Sへ出す
#include <M5Unified.h>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usb_audio.h"

extern "C" void app_main(void)
{
    auto cfg = M5.config();
    cfg.fallback_board = m5::board_t::board_M5StampS3;   // S3Aも同じ定義を使う
    cfg.internal_spk = false;          // I2Sは自前で使う
    cfg.internal_mic = false;
    cfg.internal_imu = false;
    cfg.internal_rtc = false;
    cfg.external_display_value = 0;
    M5.begin(cfg);                     // ボード判別でGPIOを触るため、I2S開始より先に呼ぶ
    // StampS3AのRGB LEDは、G38をHighにしないと電源が入らない
    gpio_reset_pin(GPIO_NUM_38);
    gpio_set_direction(GPIO_NUM_38, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_NUM_38, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    M5.Led.setBrightness(24);

    usb_audio_start();

    bool mute = false;
    uint32_t shown = 0xFFFFFFFF;
    while (true) {
        M5.update();
        if (M5.BtnA.wasPressed()) {
            mute = !mute;
            usb_audio_set_mute(mute);
        }
        // 赤=ミュート 緑=受信中 青=マイク待ち
        const uint32_t color = mute ? 0xFF0000u : usb_audio_is_streaming() ? 0x00FF00u : 0x0000FFu;
        if (color != shown) {
            shown = color;
            M5.Led.setAllColor((uint8_t)(color >> 16), (uint8_t)(color >> 8), (uint8_t)color);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

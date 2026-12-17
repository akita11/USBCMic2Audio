#include "status_led.h"
#include "board.h"

#if LED_IS_WS2812
// 青=マイク待ち 緑=受信中 赤=ミュート
#include "driver/rmt_tx.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static rmt_channel_handle_t s_ch;
static rmt_encoder_handle_t s_enc;
static int s_shown = -1;

void status_led_init(void)
{
    gpio_reset_pin(PIN_LED_POWER);
    gpio_set_direction(PIN_LED_POWER, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_LED_POWER, 1);
    vTaskDelay(pdMS_TO_TICKS(10));

    const rmt_tx_channel_config_t cc = {
        .gpio_num = PIN_LED, .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10000000,             // 1tick = 0.1us
        .mem_block_symbols = 48, .trans_queue_depth = 2,
    };
    ESP_ERROR_CHECK(rmt_new_tx_channel(&cc, &s_ch));
    const rmt_bytes_encoder_config_t ec = {
        .bit0 = { .level0 = 1, .duration0 = 3, .level1 = 0, .duration1 = 9 },
        .bit1 = { .level0 = 1, .duration0 = 9, .level1 = 0, .duration1 = 3 },
        .flags.msb_first = 1,
    };
    ESP_ERROR_CHECK(rmt_new_bytes_encoder(&ec, &s_enc));
    ESP_ERROR_CHECK(rmt_enable(s_ch));
}

void status_led_update(led_state_t st, uint32_t ms)
{
    if ((int)st == s_shown) return;
    // 送信が終わるまで残る必要があるためstatic。並びはGRB
    static const uint8_t grb[][3] = {
        [LED_WAITING] = { 0, 0, 24 }, [LED_STREAMING] = { 24, 0, 0 }, [LED_MUTED] = { 0, 24, 0 },
    };
    const rmt_transmit_config_t tc = { .loop_count = 0 };
    if (rmt_transmit(s_ch, s_enc, grb[st], 3, &tc) == ESP_OK) s_shown = st;
}

#else
// 点灯=受信中 ゆっくり点滅=マイク待ち 速い点滅=ミュート
void status_led_init(void)
{
    gpio_reset_pin(PIN_LED);
    gpio_set_level(PIN_LED, 1);
    gpio_set_direction(PIN_LED, GPIO_MODE_OUTPUT);
}

void status_led_update(led_state_t st, uint32_t ms)
{
    const uint32_t half = st == LED_MUTED ? 100 : 500;
    const int on = st == LED_STREAMING || (ms / half) % 2 == 0;
    gpio_set_level(PIN_LED, !on);
}
#endif

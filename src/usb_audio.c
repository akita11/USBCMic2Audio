// DJI Mic Mobile Receiver (USB Audio) -> XIAO ESP32S3 (USBホスト) -> I2S -> I2S DAC (UDA1334A)
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "usb/usb_host.h"
#include "usb/uac_host.h"
#include "asrc.h"
#include "usb_audio.h"

// UDA1334A (Adafruit 3678) の WSEL-DIN-BCLK と、XIAO右列の D10-D9-D8 が同じ並びになる割り当て
#define PIN_LRCK   GPIO_NUM_9      // D10 -> WSEL
#define PIN_DOUT   GPIO_NUM_8      // D9  -> DIN
#define PIN_BCLK   GPIO_NUM_7      // D8  -> BCLK
#define FS         48000
#define BLOCK      48              // 1ms
#define GAIN       1.0f            // 出力音量 (1.0 = そのまま)
#define MIX_MONO   1               // 1: L+Rを混ぜて両chへ / 0: ステレオのまま

static const char *TAG = "usbmic";

typedef enum { EV_CONNECTED, EV_ERROR, EV_GONE } ev_id_t;
typedef struct {
    ev_id_t id;
    uint8_t addr, iface;
    uac_host_device_handle_t dev;
} ev_t;

static QueueHandle_t s_evq;
static i2s_chan_handle_t s_tx;
static asrc_t s_asrc;
static uac_host_device_handle_t s_dev;
static volatile bool s_mute, s_streaming;
static int s_ch, s_sub;            // チャンネル数、1サンプルのバイト数

static void driver_cb(uint8_t addr, uint8_t iface, const uac_host_driver_event_t e, void *arg)
{
    if (e == UAC_HOST_DRIVER_EVENT_RX_CONNECTED) {
        ev_t ev = { .id = EV_CONNECTED, .addr = addr, .iface = iface };
        xQueueSend(s_evq, &ev, 0);
    }
}

static void device_cb(uac_host_device_handle_t h, const uac_host_device_event_t e, void *arg)
{
    ev_t ev = { .dev = h };
    if (e == UAC_HOST_DRIVER_EVENT_DISCONNECTED)         ev.id = EV_GONE;
    else if (e == UAC_HOST_DEVICE_EVENT_TRANSFER_ERROR)  ev.id = EV_ERROR;
    else return;
    xQueueSend(s_evq, &ev, 0);
}

static void usb_lib_task(void *arg)
{
    const usb_host_config_t cfg = { .intr_flags = ESP_INTR_FLAG_LEVEL1 };
    ESP_ERROR_CHECK(usb_host_install(&cfg));
    xTaskNotifyGive((TaskHandle_t)arg);
    while (1) {
        uint32_t flags;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
        if (flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
    }
}

static void mic_close(void)
{
    if (!s_dev) return;
    uac_host_device_close(s_dev);
    s_dev = NULL;
    s_streaming = false;
    asrc_reset(&s_asrc);
    ESP_LOGI(TAG, "マイクを閉じました");
}

static bool alt_has_fs(const uac_host_dev_alt_param_t *p)
{
    if (p->sample_freq_type == 0)
        return p->sample_freq_lower <= FS && FS <= p->sample_freq_upper;
    for (int i = 0; i < p->sample_freq_type && i < UAC_FREQ_NUM_MAX; i++)
        if (p->sample_freq[i] == FS) return true;
    return false;
}

static esp_err_t mic_open(uint8_t addr, uint8_t iface)
{
    if (s_dev) return ESP_ERR_INVALID_STATE;   // 最初の1系統だけ使う
    const uac_host_device_config_t dc = {
        .addr = addr, .iface_num = iface,
        .buffer_size = 8192, .buffer_threshold = 4096,
        .callback = device_cb,
    };
    ESP_RETURN_ON_ERROR(uac_host_device_open(&dc, &s_dev), TAG, "open");
    uac_host_printf_device_param(s_dev);

    uac_host_dev_info_t info;
    esp_err_t ret = uac_host_get_device_info(s_dev, &info);
    uac_host_dev_alt_param_t best = { 0 };
    if (ret == ESP_OK) {
        for (int alt = 1; alt <= info.iface_alt_num; alt++) {
            uac_host_dev_alt_param_t p;
            if (uac_host_get_device_alt_param(s_dev, alt, &p) != ESP_OK) continue;
            if (p.format != 1 || !alt_has_fs(&p)) continue;
            if (p.channels < 1 || p.channels > 2 || p.subframe_size < 2 || p.subframe_size > 4) continue;
            if (p.channels > best.channels ||
                (p.channels == best.channels && p.bit_resolution > best.bit_resolution)) best = p;
        }
        if (!best.channels) {
            ESP_LOGE(TAG, "48kHz PCM の設定が見つかりません");
            ret = ESP_ERR_NOT_SUPPORTED;
        }
    }
    if (ret == ESP_OK) {
        const uac_host_stream_config_t sc = {
            .channels = best.channels, .bit_resolution = best.bit_resolution, .sample_freq = FS,
        };
        s_ch = best.channels;
        s_sub = best.subframe_size;
        asrc_reset(&s_asrc);
        ret = uac_host_device_start(s_dev, &sc);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "開始できません: %s", esp_err_to_name(ret));
        mic_close();
        return ret;
    }
    uac_host_device_set_mute(s_dev, false);    // 非対応の機種では失敗するが問題ない
    s_streaming = true;
    ESP_LOGI(TAG, "受信開始 VID:PID=%04x:%04x %dch %dbit", info.VID, info.PID, s_ch, best.bit_resolution);
    return ESP_OK;
}

static float sample_to_float(const uint8_t *p, int bytes)
{
    uint32_t v = 0;                            // 左詰め32bitに揃える
    for (int i = 0; i < bytes; i++) v |= (uint32_t)p[i] << (8 * (4 - bytes + i));
    return (float)(int32_t)v / 2147483648.0f;
}

static void mic_drain(void)
{
    static uint8_t raw[2400];                  // 2ch x 2/3/4バイトのどれでも割り切れる
    uint32_t got = 0;
    if (uac_host_device_read(s_dev, raw, sizeof(raw), &got, 0) != ESP_OK) return;
    const int fb = s_ch * s_sub;
    for (uint32_t i = 0; i + fb <= got; i += fb) {
        float l = sample_to_float(&raw[i], s_sub);
        float r = s_ch == 2 ? sample_to_float(&raw[i + s_sub], s_sub) : l;
        if (MIX_MONO) l = r = 0.5f * (l + r);
        asrc_push(&s_asrc, l, r);
    }
}

static int32_t to_i32(float v)
{
    v *= GAIN;
    if (v >  0.999999f) v =  0.999999f;
    if (v < -0.999999f) v = -0.999999f;
    return (int32_t)(v * 2147483647.0f);
}

static void audio_task(void *arg)
{
    static float fb[BLOCK][2];
    static int32_t pcm[BLOCK][2];
    const int64_t t0 = esp_timer_get_time();
    int64_t t_log = t0;
    bool seen = false, warned = false;
    float gate = 1.0f;                         // ミュート切替時のプチ音防止 (約5msで変化)

    while (1) {
        ev_t ev;
        while (xQueueReceive(s_evq, &ev, 0) == pdTRUE) {
            if (ev.id == EV_CONNECTED) {
                seen = true;
                mic_open(ev.addr, ev.iface);
            } else if (ev.id == EV_GONE && ev.dev == s_dev) {
                mic_close();
            } else if (ev.id == EV_ERROR) {
                ESP_LOGW(TAG, "USB転送エラー。続くようなら受信機を挿し直してください");
            }
        }
        if (s_dev) mic_drain();
        asrc_pull(&s_asrc, fb, BLOCK);
        for (int i = 0; i < BLOCK; i++) {
            gate += s_mute ? -1.0f / 240 : 1.0f / 240;
            if (gate < 0.0f) gate = 0.0f;
            if (gate > 1.0f) gate = 1.0f;
            pcm[i][0] = to_i32(fb[i][0] * gate);
            pcm[i][1] = to_i32(fb[i][1] * gate);
        }
        size_t w;                              // DMAが空くまで待つ = 1msごとに回る
        ESP_ERROR_CHECK(i2s_channel_write(s_tx, pcm, sizeof(pcm), &w, portMAX_DELAY));

        const int64_t now = esp_timer_get_time();
        if (!seen && !warned && now - t0 > 5000000) {
            warned = true;
            ESP_LOGW(TAG, "USBオーディオが見えません。5V給電を確認し、受信機を挿し直してください");
        }
        if (s_dev && now - t_log > 5000000) {
            t_log = now;
            ESP_LOGI(TAG, "滞留=%.0f 補正=%.0fppm 枯渇=%" PRIu32 " 溢れ=%" PRIu32,
                     s_asrc.fill_avg, s_asrc.ppm, s_asrc.underruns, s_asrc.overruns);
        }
    }
}

static void i2s_init(void)
{
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    cc.dma_desc_num = 4;
    cc.dma_frame_num = BLOCK;
    cc.auto_clear = true;
    ESP_ERROR_CHECK(i2s_new_channel(&cc, &s_tx, NULL));
    const i2s_std_config_t sc = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(FS),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED, .bclk = PIN_BCLK, .ws = PIN_LRCK,
            .dout = PIN_DOUT, .din = I2S_GPIO_UNUSED,
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_tx, &sc));
    ESP_ERROR_CHECK(i2s_channel_enable(s_tx));
}

void usb_audio_set_mute(bool mute) { s_mute = mute; }
bool usb_audio_is_streaming(void) { return s_streaming; }

void usb_audio_start(void)
{
    s_evq = xQueueCreate(16, sizeof(ev_t));
    i2s_init();
    xTaskCreatePinnedToCore(usb_lib_task, "usb_lib", 4096, xTaskGetCurrentTaskHandle(), 10, NULL, 0);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    const uac_host_driver_config_t uc = {
        .create_background_task = true, .task_priority = 11, .stack_size = 4096,
        .core_id = 0, .callback = driver_cb,
    };
    ESP_ERROR_CHECK(uac_host_install(&uc));
    xTaskCreatePinnedToCore(audio_task, "audio", 6144, NULL, 9, NULL, 1);
}

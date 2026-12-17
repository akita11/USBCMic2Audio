#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { LED_WAITING, LED_STREAMING, LED_MUTED } led_state_t;
void status_led_init(void);
// 10ms程度の間隔で呼ぶ。msは起動からの時間
void status_led_update(led_state_t st, uint32_t ms);
#ifdef __cplusplus
}
#endif

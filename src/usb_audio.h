#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
void usb_audio_start(void);
void usb_audio_set_mute(bool mute);
bool usb_audio_is_streaming(void);
#ifdef __cplusplus
}
#endif

// main/dark_audio.h
// Non-blocking chiptune SFX worker with live volume control for D-ARK 25th COLOR EVOLUTION.
#pragma once

#include "dark_model.h"
#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t dark_audio_init(void);
void dark_audio_set_volume(uint8_t pct);
void dark_audio_play(dark_sfx_t sfx);
void dark_audio_deinit(void);

#ifdef __cplusplus
}
#endif

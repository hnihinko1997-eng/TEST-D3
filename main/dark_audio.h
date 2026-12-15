// main/dark_audio.h
// Non-blocking chiptune SFX worker for D-ARK 25th COLOR EVOLUTION.
#pragma once

#include "dark_model.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t dark_audio_init(void);
void dark_audio_play(dark_sfx_t sfx);
void dark_audio_deinit(void);

#ifdef __cplusplus
}
#endif

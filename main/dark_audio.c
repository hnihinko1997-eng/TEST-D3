// main/dark_audio.c
// Dedicated FreeRTOS audio worker for D-ARK 25th COLOR EVOLUTION chiptune SFX.
#include "dark_audio.h"
#include "bsp_audio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <stdint.h>
#include <string.h>

static const char *TAG = "dark_audio";

#define AUDIO_SR        16000
#define AUDIO_CHUNK     256
#define AUDIO_QUEUE_LEN 6

typedef struct {
    uint16_t freq_hz;
    uint16_t ms;
} tone_t;

static QueueHandle_t s_sfx_queue;
static TaskHandle_t s_sfx_task;
static bool s_audio_ok;
static volatile uint8_t s_volume_pct = 75U;

static void play_tone(uint16_t freq_hz, uint16_t ms) {
    if (!s_audio_ok || ms == 0U || s_volume_pct == 0U) return;
    int16_t buf[AUDIO_CHUNK];
    uint32_t total_samples = ((uint32_t)AUDIO_SR * ms) / 1000U;
    uint32_t half_period = (freq_hz > 0U) ? ((uint32_t)AUDIO_SR / (2U * freq_hz)) : 0U;
    uint32_t phase = 0;
    int16_t amp = 4200;

    while (total_samples > 0U) {
        uint32_t n = (total_samples > AUDIO_CHUNK) ? AUDIO_CHUNK : total_samples;
        for (uint32_t i = 0; i < n; i++) {
            if (half_period == 0U) {
                buf[i] = 0;
            } else {
                buf[i] = ((phase / half_period) & 1U) ? amp : -amp;
                phase++;
            }
        }
        size_t written = 0;
        (void)bsp_audio_write(buf, n * sizeof(int16_t), &written, 200);
        total_samples -= n;
    }
}

static void play_seq(const tone_t *seq, size_t count) {
    for (size_t i = 0; i < count; i++) {
        play_tone(seq[i].freq_hz, seq[i].ms);
    }
}

static void render_sfx(dark_sfx_t sfx) {
    if (s_volume_pct == 0U) return;
    switch (sfx) {
        case DARK_SFX_CURSOR: {
            const tone_t s[] = { { 1180, 22 } };
            play_seq(s, 1);
            break;
        }
        case DARK_SFX_STEP: {
            const tone_t s[] = { { 660, 16 }, { 880, 18 } };
            play_seq(s, 2);
            break;
        }
        case DARK_SFX_CONFIRM: {
            const tone_t s[] = { { 880, 35 }, { 1320, 45 } };
            play_seq(s, 2);
            break;
        }
        case DARK_SFX_CANCEL: {
            const tone_t s[] = { { 660, 35 }, { 440, 45 } };
            play_seq(s, 2);
            break;
        }
        case DARK_SFX_ALERT: {
            const tone_t s[] = { { 1320, 70 }, { 0, 30 }, { 1320, 70 }, { 0, 30 }, { 1568, 90 } };
            play_seq(s, 5);
            break;
        }
        case DARK_SFX_CARD_FOUND: {
            const tone_t s[] = { { 784, 45 }, { 1046, 45 }, { 1568, 95 } };
            play_seq(s, 3);
            break;
        }
        case DARK_SFX_CARD_SLASH: {
            // Signature D-Ark "SLASH!!" rising metallic sweep
            const tone_t s[] = {
                { 523, 28 }, { 784, 28 }, { 1175, 28 }, { 1760, 45 }, { 2349, 85 }
            };
            play_seq(s, 5);
            break;
        }
        case DARK_SFX_EVO_MATRIX: {
            const tone_t s[] = {
                { 523, 60 }, { 659, 60 }, { 784, 60 }, { 1046, 80 },
                { 988, 50 }, { 1046, 50 }, { 1318, 120 }, { 1568, 150 }
            };
            play_seq(s, 8);
            break;
        }
        case DARK_SFX_ATTACK: {
            const tone_t s[] = { { 980, 30 }, { 740, 30 }, { 520, 45 } };
            play_seq(s, 3);
            break;
        }
        case DARK_SFX_HIT: {
            const tone_t s[] = { { 360, 40 }, { 220, 55 } };
            play_seq(s, 2);
            break;
        }
        case DARK_SFX_MISS: {
            const tone_t s[] = { { 280, 45 }, { 200, 50 } };
            play_seq(s, 2);
            break;
        }
        case DARK_SFX_WIN: {
            const tone_t s[] = { { 659, 60 }, { 784, 60 }, { 1046, 80 }, { 1318, 140 } };
            play_seq(s, 4);
            break;
        }
        case DARK_SFX_LOSE: {
            const tone_t s[] = { { 440, 80 }, { 370, 80 }, { 294, 150 } };
            play_seq(s, 3);
            break;
        }
        case DARK_SFX_BREAD: {
            const tone_t s[] = { { 587, 40 }, { 880, 40 }, { 1175, 70 } };
            play_seq(s, 3);
            break;
        }
        case DARK_SFX_HEAL: {
            const tone_t s[] = { { 523, 45 }, { 659, 45 }, { 784, 45 }, { 1046, 95 } };
            play_seq(s, 4);
            break;
        }
        default:
            break;
    }
}

static void audio_task(void *arg) {
    (void)arg;
    dark_sfx_t sfx;
    for (;;) {
        if (xQueueReceive(s_sfx_queue, &sfx, portMAX_DELAY) == pdTRUE) {
            render_sfx(sfx);
        }
    }
}

esp_err_t dark_audio_init(void) {
    esp_err_t err = bsp_audio_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "bsp_audio_init failed: %s", esp_err_to_name(err));
        return err;
    }
    (void)bsp_audio_set_format(AUDIO_SR, 16, 1);
    (void)bsp_audio_set_volume(s_volume_pct);
    s_audio_ok = true;

    s_sfx_queue = xQueueCreate(AUDIO_QUEUE_LEN, sizeof(dark_sfx_t));
    if (!s_sfx_queue) return ESP_ERR_NO_MEM;
    if (xTaskCreate(audio_task, "dark_audio", 3072, NULL, 3, &s_sfx_task) != pdPASS) {
        vQueueDelete(s_sfx_queue);
        s_sfx_queue = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void dark_audio_set_volume(uint8_t pct) {
    if (pct > 100U) pct = 100U;
    s_volume_pct = pct;
    if (s_audio_ok) {
        (void)bsp_audio_set_volume(pct);
    }
}

void dark_audio_play(dark_sfx_t sfx) {
    if (!s_audio_ok || !s_sfx_queue || sfx == DARK_SFX_NONE || s_volume_pct == 0U) return;
    (void)xQueueSend(s_sfx_queue, &sfx, 0);
}

void dark_audio_deinit(void) {
    s_audio_ok = false;
    if (s_sfx_task) { vTaskDelete(s_sfx_task); s_sfx_task = NULL; }
    if (s_sfx_queue) { vQueueDelete(s_sfx_queue); s_sfx_queue = NULL; }
}

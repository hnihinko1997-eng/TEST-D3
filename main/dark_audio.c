// main/dark_audio.c
// Chiptune synthesizer for Card Slash, Matrix Evolution, Radar, and Battle SFX.
#include "dark_audio.h"

#include "bsp_audio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <stdint.h>
#include <string.h>

#define AUDIO_SAMPLE_RATE   16000U
#define AUDIO_CHUNK_SAMPLES 256U
#define AUDIO_QUEUE_DEPTH   8U
#define AUDIO_AMPLITUDE     5000

typedef struct {
    uint16_t freq_hz;
    uint16_t dur_ms;
} tone_note_t;

static const char *TAG = "dark_audio";
static QueueHandle_t s_queue;
static TaskHandle_t s_task;
static bool s_ready;

static void play_note(uint16_t freq_hz, uint16_t dur_ms) {
    int16_t buf[AUDIO_CHUNK_SAMPLES];
    uint32_t total = (AUDIO_SAMPLE_RATE * (uint32_t)dur_ms) / 1000U;
    uint32_t period = (freq_hz > 0U) ? (AUDIO_SAMPLE_RATE / freq_hz) : 0U;
    uint32_t phase = 0;

    while (total > 0U) {
        uint32_t n = (total < AUDIO_CHUNK_SAMPLES) ? total : AUDIO_CHUNK_SAMPLES;
        if (period == 0U) {
            memset(buf, 0, n * sizeof(int16_t));
        } else {
            uint32_t half = period / 2U;
            for (uint32_t i = 0; i < n; i++) {
                buf[i] = (phase < half) ? AUDIO_AMPLITUDE : -AUDIO_AMPLITUDE;
                if (++phase >= period) phase = 0U;
            }
        }
        if (bsp_audio_write(buf, n * sizeof(int16_t)) != ESP_OK) break;
        total -= n;
    }
}

static void play_seq(const tone_note_t *seq, size_t n) {
    for (size_t i = 0; i < n; i++) {
        play_note(seq[i].freq_hz, seq[i].dur_ms);
    }
}

static void render_sfx(dark_sfx_t sfx) {
    static const tone_note_t k_cursor[]    = { { 1568, 30 } };
    static const tone_note_t k_confirm[]   = { { 1175, 40 }, { 1760, 55 } };
    static const tone_note_t k_cancel[]    = { { 784, 45 }, { 523, 65 } };
    static const tone_note_t k_radar[]     = { { 1319, 45 }, { 0, 35 }, { 1760, 45 }, { 0, 35 }, { 2093, 60 } };
    static const tone_note_t k_card_find[] = { { 1047, 50 }, { 1319, 50 }, { 1568, 50 }, { 2093, 110 } };
    // Signature rising cyber "SLASH!!" sweep
    static const tone_note_t k_slash[]     = {
        { 660, 28 }, { 988, 28 }, { 1319, 28 }, { 1760, 32 }, { 2349, 45 }, { 2637, 90 }
    };
    // Heroic Matrix Evolution arpeggio
    static const tone_note_t k_evo[]       = {
        { 587, 55 }, { 784, 55 }, { 988, 55 }, { 1175, 65 },
        { 0, 25 }, { 1319, 65 }, { 1568, 70 }, { 2093, 180 }
    };
    static const tone_note_t k_attack[]    = { { 1661, 35 }, { 1245, 35 }, { 932, 45 }, { 622, 60 } };
    static const tone_note_t k_hit[]       = { { 1397, 45 }, { 1865, 65 } };
    static const tone_note_t k_miss[]      = { { 330, 85 } };
    static const tone_note_t k_win[]       = { { 1047, 65 }, { 1319, 65 }, { 1568, 65 }, { 2093, 140 } };
    static const tone_note_t k_lose[]      = { { 587, 85 }, { 523, 85 }, { 440, 140 } };
    static const tone_note_t k_bread[]     = { { 880, 45 }, { 0, 25 }, { 1175, 45 }, { 0, 25 }, { 1397, 65 } };
    static const tone_note_t k_heal[]      = { { 784, 50 }, { 1047, 50 }, { 1319, 50 }, { 1760, 90 } };

    switch (sfx) {
        case DARK_SFX_CURSOR:     play_seq(k_cursor, sizeof(k_cursor) / sizeof(k_cursor[0])); break;
        case DARK_SFX_CONFIRM:    play_seq(k_confirm, sizeof(k_confirm) / sizeof(k_confirm[0])); break;
        case DARK_SFX_CANCEL:     play_seq(k_cancel, sizeof(k_cancel) / sizeof(k_cancel[0])); break;
        case DARK_SFX_RADAR:      play_seq(k_radar, sizeof(k_radar) / sizeof(k_radar[0])); break;
        case DARK_SFX_CARD_FOUND: play_seq(k_card_find, sizeof(k_card_find) / sizeof(k_card_find[0])); break;
        case DARK_SFX_CARD_SLASH: play_seq(k_slash, sizeof(k_slash) / sizeof(k_slash[0])); break;
        case DARK_SFX_EVO_MATRIX: play_seq(k_evo, sizeof(k_evo) / sizeof(k_evo[0])); break;
        case DARK_SFX_ATTACK:     play_seq(k_attack, sizeof(k_attack) / sizeof(k_attack[0])); break;
        case DARK_SFX_HIT:        play_seq(k_hit, sizeof(k_hit) / sizeof(k_hit[0])); break;
        case DARK_SFX_MISS:       play_seq(k_miss, sizeof(k_miss) / sizeof(k_miss[0])); break;
        case DARK_SFX_WIN:        play_seq(k_win, sizeof(k_win) / sizeof(k_win[0])); break;
        case DARK_SFX_LOSE:       play_seq(k_lose, sizeof(k_lose) / sizeof(k_lose[0])); break;
        case DARK_SFX_BREAD:      play_seq(k_bread, sizeof(k_bread) / sizeof(k_bread[0])); break;
        case DARK_SFX_HEAL:       play_seq(k_heal, sizeof(k_heal) / sizeof(k_heal[0])); break;
        default: break;
    }
}

static void audio_task(void *arg) {
    (void)arg;
    dark_sfx_t sfx;
    for (;;) {
        if (xQueueReceive(s_queue, &sfx, portMAX_DELAY) == pdTRUE) {
            if (sfx == DARK_SFX_NONE) break;
            render_sfx(sfx);
        }
    }
    s_task = NULL;
    vTaskDelete(NULL);
}

esp_err_t dark_audio_init(void) {
    if (s_ready) return ESP_OK;
    esp_err_t err = bsp_audio_set_format(AUDIO_SAMPLE_RATE, 16, 1);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Audio format init failed: %s", esp_err_to_name(err));
        return err;
    }
    bsp_audio_set_volume(75);
    s_queue = xQueueCreate(AUDIO_QUEUE_DEPTH, sizeof(dark_sfx_t));
    if (!s_queue) return ESP_ERR_NO_MEM;
    if (xTaskCreate(audio_task, "dark_audio", 3072, NULL, 3, &s_task) != pdPASS) {
        vQueueDelete(s_queue);
        s_queue = NULL;
        return ESP_ERR_NO_MEM;
    }
    s_ready = true;
    return ESP_OK;
}

void dark_audio_play(dark_sfx_t sfx) {
    if (!s_ready || !s_queue || sfx == DARK_SFX_NONE) return;
    (void)xQueueSend(s_queue, &sfx, 0);
}

void dark_audio_deinit(void) {
    if (!s_ready) return;
    s_ready = false;
    dark_sfx_t stop = DARK_SFX_NONE;
    if (s_queue) (void)xQueueSend(s_queue, &stop, pdMS_TO_TICKS(100));
}

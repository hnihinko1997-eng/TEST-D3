// main/main.c
// Entry point for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.) on FoloToy AI Passport.
#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_i2c.h"
#include "bsp_pins.h"
#include "dark_audio.h"
#include "dark_model.h"
#include "dark_store.h"
#include "dark_ui.h"
#include "key_guard.h"

#include "esp_log.h"
#include "esp_random.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "d_ark";

#define INPUT_QUEUE_DEPTH   12
#define GAME_TICK_MS        100
#define BATTERY_POLL_TICKS  50   /* poll battery every 5 s */
#define KEY_GUARD_MAX_US    (10LL * 1000 * 1000)

typedef struct {
    bsp_btn_t btn;
    bsp_btn_ev_t ev;
} btn_msg_t;

static dark_model_t s_model;
static QueueHandle_t s_input_queue;
static volatile bool s_input_ready;
static key_guard_t s_key_guard;
static bool s_battery_ok;
static int s_battery_soc = -1;

// Button callback runs on esp_timer task: must be strictly non-blocking.
static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    // Consume the wake-key guard before readiness check (key_wake_contract).
    const bool was_armed = s_key_guard.armed;
    if (key_guard_consume(&s_key_guard, ev == BSP_BTN_RELEASE, esp_timer_get_time())) {
        if (was_armed && !s_key_guard.armed) {
            ESP_LOGI(TAG, "Wake key released; input active");
        }
        return;
    }
    if (!s_input_ready || !s_input_queue) return;
    const btn_msg_t msg = { .btn = btn, .ev = ev };
    (void)xQueueSend(s_input_queue, &msg, 0);
}

static bool map_button_to_input(const dark_model_t *m, const btn_msg_t *msg,
                                dark_input_t *out) {
    if (msg->ev == BSP_BTN_LONG && msg->btn == BSP_BTN_OK) {
        *out = DARK_INPUT_OK_LONG;
        return true;
    }

    // Use immediate press edge for fast timing/mashing screens
    const bool fast_mode = (m->screen == DARK_SCREEN_TRAIN ||
                            m->screen == DARK_SCREEN_BATTLE_CHARGE);
    if (fast_mode) {
        if (msg->ev != BSP_BTN_PRESS) return false;
    } else {
        if (msg->ev != BSP_BTN_CLICK) return false;
    }

    if (msg->btn == BSP_BTN_UP) {
        *out = DARK_INPUT_UP;
        return true;
    }
    if (msg->btn == BSP_BTN_DOWN) {
        *out = DARK_INPUT_DOWN;
        return true;
    }
    if (msg->btn == BSP_BTN_OK) {
        *out = DARK_INPUT_OK;
        return true;
    }
    return false;
}

static void game_task(void *arg) {
    (void)arg;
    TickType_t last_tick = xTaskGetTickCount();
    uint32_t bat_counter = 0;

    for (;;) {
        btn_msg_t msg;
        TickType_t wait_ticks = pdMS_TO_TICKS(GAME_TICK_MS);
        bool had_input = false;

        if (xQueueReceive(s_input_queue, &msg, wait_ticks) == pdTRUE) {
            do {
                dark_input_t in;
                if (map_button_to_input(&s_model, &msg, &in)) {
                    dark_handle_input(&s_model, in);
                    had_input = true;
                }
            } while (xQueueReceive(s_input_queue, &msg, 0) == pdTRUE);
        }

        TickType_t now = xTaskGetTickCount();
        uint32_t elapsed_ms = (uint32_t)((now - last_tick) * portTICK_PERIOD_MS);
        if (elapsed_ms >= GAME_TICK_MS) {
            dark_tick(&s_model, elapsed_ms);
            last_tick = now;

            if (s_battery_ok && (++bat_counter >= BATTERY_POLL_TICKS)) {
                bat_counter = 0;
                s_battery_soc = bsp_battery_soc();
            }
        } else if (!had_input) {
            continue;
        }

        dark_sfx_t sfx = dark_take_sfx(&s_model);
        if (sfx != DARK_SFX_NONE) {
            dark_audio_play(sfx);
        }

        if (dark_take_dirty(&s_model)) {
            dark_store_request_save(&s_model);
        }

        if (bsp_lvgl_lock(100)) {
            dark_ui_render(&s_model, s_battery_soc);
            bsp_lvgl_unlock();
        }
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.) starting");

    const uint32_t wake_causes = esp_sleep_get_wakeup_causes();
    if (wake_causes & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
        key_guard_arm(&s_key_guard, esp_timer_get_time(), KEY_GUARD_MAX_US);
    }

    bsp_i2c_init();

    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "Display/LVGL init failed (MOSI=%d SCLK=%d CS=%d DC=%d BL=%d)",
                 BSP_LCD_MOSI, BSP_LCD_SCLK, BSP_LCD_CS, BSP_LCD_DC, BSP_LCD_BL);
        return;
    }
    bsp_display_backlight(100);

    dark_init(&s_model, esp_random());

    if (dark_store_init() == ESP_OK) {
        if (dark_store_load(&s_model)) {
            ESP_LOGI(TAG, "Loaded saved partner: %s LV.%u",
                     dark_form_info(s_model.base_form)->name, (unsigned)s_model.level);
        }
    }

    if (dark_audio_init() != ESP_OK) {
        ESP_LOGW(TAG, "Audio unavailable; continuing silently");
    }

    s_battery_ok = (bsp_battery_init() == ESP_OK);
    if (s_battery_ok) {
        s_battery_soc = bsp_battery_soc();
    }

    s_input_queue = xQueueCreate(INPUT_QUEUE_DEPTH, sizeof(btn_msg_t));
    if (!s_input_queue) {
        ESP_LOGE(TAG, "Failed to create input queue");
        return;
    }

    if (bsp_button_init(on_key, NULL) != ESP_OK) {
        ESP_LOGE(TAG, "Button init failed");
    } else if (s_key_guard.armed) {
        const bool released = bsp_button_read_mv() >= BSP_BTN_MV_RELEASED_MIN;
        key_guard_sync_released(&s_key_guard, released);
    }

    if (bsp_lvgl_lock(1000)) {
        dark_ui_init(&s_model, s_battery_soc);
        bsp_lvgl_unlock();
        s_input_ready = true;
    }

    if (xTaskCreate(game_task, "dark_game", 4096, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Failed to start game task");
    }
}

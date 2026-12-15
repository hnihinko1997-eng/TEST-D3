// main/dark_store.c
// Background FreeRTOS task persisting CRC32-verified D-ARK state to NVS.
#include "dark_store.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#define STORE_NAMESPACE "dark25"
#define STORE_KEY       "takato_v1"

typedef struct {
    uint8_t bytes[DARK_SAVE_BLOB_SIZE];
} store_msg_t;

static const char *TAG = "dark_store";
static QueueHandle_t s_queue;
static nvs_handle_t s_nvs;
static bool s_ready;

static void store_task(void *arg) {
    (void)arg;
    store_msg_t msg;
    for (;;) {
        if (xQueueReceive(s_queue, &msg, portMAX_DELAY) == pdTRUE) {
            esp_err_t err = nvs_set_blob(s_nvs, STORE_KEY, msg.bytes, sizeof(msg.bytes));
            if (err == ESP_OK) err = nvs_commit(s_nvs);
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "NVS save failed: %s", esp_err_to_name(err));
            }
        }
    }
}

esp_err_t dark_store_init(void) {
    if (s_ready) return ESP_OK;
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        err = nvs_flash_erase();
        if (err == ESP_OK) err = nvs_flash_init();
    }
    if (err != ESP_OK) return err;

    err = nvs_open(STORE_NAMESPACE, NVS_READWRITE, &s_nvs);
    if (err != ESP_OK) return err;

    s_queue = xQueueCreate(1, sizeof(store_msg_t));
    if (!s_queue) {
        nvs_close(s_nvs);
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(store_task, "dark_store", 3072, NULL, 2, NULL) != pdPASS) {
        vQueueDelete(s_queue);
        s_queue = NULL;
        nvs_close(s_nvs);
        return ESP_ERR_NO_MEM;
    }
    s_ready = true;
    return ESP_OK;
}

bool dark_store_load(dark_model_t *model) {
    if (!s_ready || !model) return false;
    uint8_t buf[DARK_SAVE_BLOB_SIZE];
    size_t len = sizeof(buf);
    if (nvs_get_blob(s_nvs, STORE_KEY, buf, &len) != ESP_OK || len != sizeof(buf)) {
        return false;
    }
    return dark_deserialize(model, buf, len);
}

void dark_store_request_save(const dark_model_t *model) {
    if (!s_ready || !s_queue || !model) return;
    store_msg_t msg;
    if (dark_serialize(model, msg.bytes, sizeof(msg.bytes)) == sizeof(msg.bytes)) {
        (void)xQueueOverwrite(s_queue, &msg);
    }
}

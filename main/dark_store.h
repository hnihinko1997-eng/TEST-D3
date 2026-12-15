// main/dark_store.h
// Asynchronous NVS persistence for D-ARK 25th COLOR EVOLUTION.
#pragma once

#include "dark_model.h"
#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t dark_store_init(void);
bool dark_store_load(dark_model_t *model);
void dark_store_request_save(const dark_model_t *model);

#ifdef __cplusplus
}
#endif

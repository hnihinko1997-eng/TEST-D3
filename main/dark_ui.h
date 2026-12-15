// main/dark_ui.h
// Full-color LVGL 9.5 UI for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.)
#pragma once

#include "dark_model.h"

#ifdef __cplusplus
extern "C" {
#endif

// Build the Takato Red/White D-Ark screen (caller must hold bsp_lvgl_lock).
void dark_ui_init(const dark_model_t *m, int battery_soc);

// Refresh all widgets and full-color RGB565 sprites (caller must hold bsp_lvgl_lock).
void dark_ui_render(const dark_model_t *m, int battery_soc);

#ifdef __cplusplus
}
#endif

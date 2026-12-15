// main/dark_ui.h
// Deep-crimson circular LCD UI for D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.)
#pragma once

#include "dark_model.h"

#ifdef __cplusplus
extern "C" {
#endif

void dark_ui_init(const dark_model_t *m, int battery_soc);
void dark_ui_render(const dark_model_t *m, int battery_soc);

#ifdef __cplusplus
}
#endif

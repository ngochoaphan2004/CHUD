#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include "ui.h"

// PRIVATE FUNCTIONS
void ui_screen_change(ui_screen_t* target, lv_screen_load_anim_t fademode, int spd, int delay);

#ifdef __cplusplus
}
#endif
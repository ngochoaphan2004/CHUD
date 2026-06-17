#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "ui.h"

extern ui_screen_t settings_screen;

void settings_screen_init(void);
void settings_screen_destroy(void);

#ifdef __cplusplus
}
#endif

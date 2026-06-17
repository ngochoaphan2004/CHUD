#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "ui.h"

extern ui_screen_t home_screen;

void home_screen_init(void);
void home_screen_destroy(void);

#ifdef __cplusplus
}
#endif

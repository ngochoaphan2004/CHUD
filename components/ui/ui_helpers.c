#include "ui_helpers.h"

void ui_screen_change(ui_screen_t* target, lv_screen_load_anim_t fademode, int spd, int delay)
{
    if (target == NULL)
        return;
    if (target->screen == NULL)
        target->screen_init_fn();
    lv_screen_load_anim(target->screen, fademode, spd, delay, false);
}
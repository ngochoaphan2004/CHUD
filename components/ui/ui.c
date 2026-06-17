#include "ui.h"

lv_subject_t vehicle_rpm;
lv_subject_t vehicle_speed;

void ui_init(lv_disp_t* disp)
{
    if (disp == NULL) {
        disp = lv_display_get_default();
    }

    lv_theme_default_init(disp, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_RED), true, LV_FONT_DEFAULT);

    lv_subject_init_int(&vehicle_rpm, 0);
    lv_subject_set_min_value_int(&vehicle_rpm, 0);
    lv_subject_set_max_value_int(&vehicle_rpm, 8000);

    lv_subject_init_int(&vehicle_speed, 0);
    lv_subject_set_min_value_int(&vehicle_speed, 0);
    // lv_subject_set_max_value_int(&vehicle_speed, 500);

    home_screen_init();
    lv_disp_load_scr(home_screen.screen);
}

void ui_destroy(void)
{
    home_screen_destroy();
    settings_screen_destroy();

    lv_subject_deinit(&vehicle_rpm);
    lv_subject_deinit(&vehicle_speed);
}

inline void ui_set_vehicle_rpm(int32_t rpm)
{
    if (rpm <= vehicle_rpm.max_value.num) {
        lv_subject_set_int(&vehicle_rpm, rpm);
    }
}

inline void ui_set_vehicle_rpm_max(int32_t rpm_max)
{
    lv_subject_set_max_value_int(&vehicle_rpm, rpm_max);
}

inline void ui_set_vehicle_speed(int32_t speed)
{
    lv_subject_set_int(&vehicle_speed, speed);
}

inline uint32_t ui_flush(void)
{
    return lv_timer_handler();
}
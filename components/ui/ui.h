#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

// Describes the properties of a screen
typedef struct {
    lv_obj_t* screen;
    void (*screen_init_fn)(void);
    void (*screen_destroy_fn)(void);
} ui_screen_t;

#define UI_SCREEN_CHANGE_SPEED 250

#include "screens/home_screen.h"
#include "screens/settings_screen.h"

#define LV_OBJ_FLAG_INTERACTIVE LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_CLICK_FOCUSABLE | LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_SNAPPABLE | LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_SCROLL_MOMENTUM | LV_OBJ_FLAG_SCROLL_CHAIN

// Images and image sets
LV_IMG_DECLARE(gauge6000_320_png);
LV_IMG_DECLARE(gauge8000_320_png);

// Fonts
LV_FONT_DECLARE(roboto_bold_128);
LV_FONT_DECLARE(roboto_regular_24);

#define FONT_XX_LARGE &roboto_bold_128
#define FONT_MEDIUM   &roboto_regular_24

// Colors
#define COLOR_PRIMARY      lv_color_hex(0x66D4CF)
#define COLOR_DARK_PRIMARY lv_color_hex(0x01547A)
#define COLOR_SECONDARY    lv_color_hex(0xFF453A)
#define COLOR_RED          lv_color_hex(0xFF453A)
#define COLOR_YELLOW       lv_color_hex(0xFED608)
#define COLOR_GREEN        lv_color_hex(0x32D74B)
#define COLOR_BLUE         lv_color_hex(0x0A84FF)
#define COLOR_WHITE        lv_color_hex(0xFFFFFF)

// Subjects
extern lv_subject_t vehicle_rpm;
extern lv_subject_t vehicle_speed;

// Public functions
void ui_init(lv_disp_t* disp);
void ui_destroy(void);

void ui_set_vehicle_rpm(int32_t rpm);
void ui_set_vehicle_rpm_max(int32_t rpm_max);
void ui_set_vehicle_speed(int32_t speed);

uint32_t ui_flush(void);

#ifdef __cplusplus
}
#endif

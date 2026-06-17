#include "esp_log.h"

#include "home_screen.h"
#include "ui_helpers.h"

#define RPM_ARC_WIDTH 16
#define RPM_ARC_START_ANGLE 120
#define RPM_ARC_END_ANGLE 420

ui_screen_t home_screen = {
    .screen = NULL,
    .screen_init_fn = home_screen_init,
    .screen_destroy_fn = home_screen_destroy,
};

typedef struct {
    lv_image_dsc_t* rpm_gauge_img;
    lv_obj_t* rpm_arc;
    lv_obj_t* rpm_label;

    lv_observer_t* vehicle_rpm_observer;
    lv_observer_t* vehicle_speed_observer;
} home_ui_t;

static home_ui_t _home_ui;

// static const char* TAG = "home_screen";

static void home_screen_event_cb(lv_event_t* e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    // ESP_LOGI(TAG, "home_screen_event_cb: .event_code = %d", event_code);
    if (event_code == LV_EVENT_GESTURE) {
        lv_dir_t gesture_dir = lv_indev_get_gesture_dir(lv_indev_active());
        // ESP_LOGI(TAG, "home_screen_event_cb: .event_code = LV_EVENT_GESTURE, .gesture_dir = %d", gesture_dir);
        if (gesture_dir == LV_DIR_BOTTOM) {
            lv_indev_wait_release(lv_indev_active());
            ui_screen_change(&settings_screen, LV_SCR_LOAD_ANIM_MOVE_BOTTOM, UI_SCREEN_CHANGE_SPEED, 0);
        }
    }
    // else if (event_code == LV_EVENT_SCREEN_UNLOADED) {
    //     ESP_LOGI(TAG, "home_screen_event_cb: .event_code = LV_EVENT_SCREEN_UNLOADED");
    //     home_screen_destroy();
    // }
}

static void home_rpm_arc_value_changed_observer_cb(lv_observer_t* observer, lv_subject_t* subject)
{
    LV_UNUSED(observer);

    int32_t value = lv_subject_get_int(subject);
    int32_t max_value = subject->max_value.num - 2000;
    lv_image_dsc_t* rpm_gauge_img = (lv_image_dsc_t*)&gauge8000_320_png;

    if (subject->max_value.num <= 6000) {
        max_value = subject->max_value.num - 1000;
        rpm_gauge_img = (lv_image_dsc_t*)&gauge6000_320_png;
    }

    lv_arc_set_value(_home_ui.rpm_arc, value);
    lv_obj_set_style_arc_color(_home_ui.rpm_arc, (value < max_value) ? COLOR_WHITE : COLOR_RED, LV_PART_INDICATOR);
    if (_home_ui.rpm_gauge_img != rpm_gauge_img) {
        lv_obj_set_style_bg_image_src(_home_ui.rpm_arc, rpm_gauge_img, LV_PART_MAIN);
        lv_arc_set_range(_home_ui.rpm_arc, subject->min_value.num, subject->max_value.num);
    }
    lv_label_set_text_fmt(_home_ui.rpm_label, "%d", (int)value);
}

void home_screen_init(void)
{
    if (home_screen.screen)
        return;

    _home_ui.rpm_gauge_img = vehicle_rpm.max_value.num <= 6000 ? (lv_image_dsc_t*)&gauge6000_320_png : (lv_image_dsc_t*)&gauge8000_320_png;

    home_screen.screen = lv_obj_create(NULL);

    lv_obj_t* gauge_component = lv_obj_create(home_screen.screen);
    lv_obj_remove_style_all(gauge_component);
    lv_obj_set_width(gauge_component, LV_SIZE_CONTENT);
    lv_obj_set_height(gauge_component, LV_SIZE_CONTENT);
    lv_obj_set_align(gauge_component, LV_ALIGN_CENTER);

    // Speed Label
    lv_obj_t* speed_label = lv_label_create(gauge_component);
    lv_obj_set_style_text_font(speed_label, FONT_XX_LARGE, LV_PART_MAIN);
    lv_obj_set_align(speed_label, LV_ALIGN_CENTER);

    _home_ui.vehicle_speed_observer = lv_label_bind_text(speed_label, &vehicle_speed, "%d");

    // Speed Unit Label
    lv_obj_t* speed_unit_label = lv_label_create(gauge_component);
    lv_obj_set_style_text_font(speed_unit_label, FONT_MEDIUM, LV_PART_MAIN);
    lv_obj_align(speed_unit_label, LV_ALIGN_CENTER, 0, 72);
    lv_label_set_text(speed_unit_label, "km/h");

    // RPM Arc
    _home_ui.rpm_arc = lv_arc_create(gauge_component);
    lv_obj_remove_flag(_home_ui.rpm_arc, LV_OBJ_FLAG_INTERACTIVE);
    lv_obj_set_align(_home_ui.rpm_arc, LV_ALIGN_CENTER);
    lv_obj_set_size(_home_ui.rpm_arc, _home_ui.rpm_gauge_img->header.w, _home_ui.rpm_gauge_img->header.h);

    lv_obj_set_style_bg_image_src(_home_ui.rpm_arc, _home_ui.rpm_gauge_img, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(_home_ui.rpm_arc, 0, LV_PART_MAIN);

    lv_obj_set_style_arc_width(_home_ui.rpm_arc, RPM_ARC_WIDTH, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(_home_ui.rpm_arc, false, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(_home_ui.rpm_arc, COLOR_WHITE, LV_PART_INDICATOR);

    lv_obj_set_style_bg_opa(_home_ui.rpm_arc, 0, LV_PART_KNOB);

    lv_arc_set_bg_angles(_home_ui.rpm_arc, RPM_ARC_START_ANGLE, RPM_ARC_END_ANGLE);
    lv_arc_set_range(_home_ui.rpm_arc, vehicle_rpm.min_value.num, vehicle_rpm.max_value.num);
    lv_arc_set_value(_home_ui.rpm_arc, 0);

    // RPM Label
    _home_ui.rpm_label = lv_label_create(gauge_component);
    lv_obj_set_style_text_font(_home_ui.rpm_label, FONT_MEDIUM, LV_PART_MAIN);
    lv_obj_align(_home_ui.rpm_label, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_label_set_text(_home_ui.rpm_label, "0");

    lv_obj_t* rpm_unit_label = lv_label_create(gauge_component);
    lv_obj_set_style_text_font(rpm_unit_label, FONT_MEDIUM, LV_PART_MAIN);
    lv_obj_set_align(rpm_unit_label, LV_ALIGN_BOTTOM_MID);
    lv_label_set_text(rpm_unit_label, "rpm");

    // Add observer
    _home_ui.vehicle_rpm_observer = lv_subject_add_observer(&vehicle_rpm, home_rpm_arc_value_changed_observer_cb, NULL);

    // Add home_screen event
    lv_obj_add_event_cb(home_screen.screen, home_screen_event_cb, LV_EVENT_GESTURE, NULL);
    // lv_obj_add_event_cb(home_screen.screen, home_screen_event_cb, LV_EVENT_SCREEN_UNLOADED, NULL);
}

void home_screen_destroy(void)
{
    // ESP_LOGI(TAG, "home_screen_destroy()");

    if (_home_ui.vehicle_speed_observer)
        lv_observer_remove(_home_ui.vehicle_speed_observer);

    if (_home_ui.vehicle_rpm_observer)
        lv_observer_remove(_home_ui.vehicle_rpm_observer);

    if (home_screen.screen)
        lv_obj_del(home_screen.screen);

    home_screen.screen = NULL;

    _home_ui.vehicle_speed_observer = NULL;
    _home_ui.vehicle_rpm_observer = NULL;
}
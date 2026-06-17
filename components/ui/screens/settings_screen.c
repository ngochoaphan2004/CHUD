#include "esp_log.h"

#include "ui.h"
#include "ui_helpers.h"

// static const char* TAG = "settings_screen";

ui_screen_t settings_screen = {
    .screen = NULL,
    .screen_init_fn = settings_screen_init,
    .screen_destroy_fn = settings_screen_destroy,
};

lv_obj_t* _label = NULL;

static void settings_screen_event_cb(lv_event_t* e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    // ESP_LOGI(TAG, "settings_screen_event_cb: .event_code = %d", event_code);
    if (event_code == LV_EVENT_GESTURE) {
        lv_dir_t gesture_dir = lv_indev_get_gesture_dir(lv_indev_active());
        // ESP_LOGI(TAG, "settings_screen_event_cb: .event_code = LV_EVENT_GESTURE, .gesture_dir = %d", gesture_dir);
        if (gesture_dir == LV_DIR_TOP) {
            lv_indev_wait_release(lv_indev_active());
            ui_screen_change(&home_screen, LV_SCR_LOAD_ANIM_MOVE_TOP, UI_SCREEN_CHANGE_SPEED, 0);
        }
    } else if (event_code == LV_EVENT_SCREEN_UNLOADED) {
        // ESP_LOGI(TAG, "settings_screen_event_cb: .event_code = LV_EVENT_SCREEN_UNLOADED");
        settings_screen_destroy();
    }
}

void settings_screen_init(void)
{
    if (settings_screen.screen)
        return;

    // ESP_LOGI(TAG, "settings_screen_init()");

    settings_screen.screen = lv_obj_create(NULL);

    _label = lv_label_create(settings_screen.screen);
    lv_obj_set_style_text_font(_label, FONT_MEDIUM, LV_PART_MAIN);
    lv_obj_set_align(_label, LV_ALIGN_CENTER);
    lv_label_set_text(_label, "settings_screen");

    // Add settings_screen event
    lv_obj_add_event_cb(settings_screen.screen, settings_screen_event_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(settings_screen.screen, settings_screen_event_cb, LV_EVENT_SCREEN_UNLOADED, NULL);
}

void settings_screen_destroy(void)
{
    // ESP_LOGI(TAG, "settings_screen_destroy()");

    if (settings_screen.screen)
        lv_obj_del(settings_screen.screen);

    settings_screen.screen = NULL;
}
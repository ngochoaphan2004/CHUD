#include "bsp/esp-bsp.h"
#include "ui.h"

#include "app_fsm.h"

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 3
#endif

#include "bsp/log.h"

#include "esp_sleep.h"

#if BSP_LOG_LEVEL
static const char* TAG = "myhud";
#endif

#define FSM_ENTER_SLEEP_RATE     5000
#define FSM_VEHICLE_POLLING_RATE 200
#define FSM_RETRY_RATE           1000
#define FSM_SYSTEM_INIT_RATE     200

#if BSP_CAPS_LIGHT_SENSOR
static void auto_backlight_task(void* pvParameters)
{
    BSP_LOGI(TAG, "Backlight task started");
    while (1) {
        bsp_display_brightness_update(BSP_DISP_BRIGHTNESS_AUTO);
        vTaskDelay(pdMS_TO_TICKS(100)); // 10Hz update rate
    }
}
#endif

void app_main(void)
{
    esp_err_t err;

    app_fsm_ctx_t app_fsm;

#if BSP_CAPS_LIGHT_SENSOR
    fsm_init(&app_fsm, STATE_SENSOR_INIT);
    TaskHandle_t backlight_task_handle = NULL;
#else
    fsm_init(&app_fsm, STATE_DISPLAY_INIT);
#endif

#if BSP_CAPS_OBDCAN
    obdcan_data_t obdcan_data = { 0 };
#endif

    while (true) {
        switch (fsm_get_state(&app_fsm)) {
#if BSP_CAPS_LIGHT_SENSOR
        case STATE_SENSOR_INIT: {
            BSP_LOGI(TAG, "Initializing light sensor...");
            if ((err = bsp_light_sensor_init()) == ESP_OK) {
                BSP_LOGI(TAG, "Light sensor initialized");
                fsm_set_state(&app_fsm, STATE_DISPLAY_INIT, true);
            } else {
                BSP_LOGW(TAG, "Light sensor init failed (%s). Retrying...", esp_err_to_name(err));
                fsm_set_delay(&app_fsm, FSM_RETRY_RATE);
            }
            break;
        }
#endif
        case STATE_DISPLAY_INIT: {
            BSP_LOGI(TAG, "Initializing display...");
            if ((err = bsp_display_init()) == ESP_OK) {
                BSP_LOGI(TAG, "Display initialized");
                fsm_set_state(&app_fsm, STATE_UI_INIT, true);
            } else {
                BSP_LOGW(TAG, "Display init failed (%s). Retrying...", esp_err_to_name(err));
                fsm_set_delay(&app_fsm, FSM_RETRY_RATE);
            }
            break;
        }
        case STATE_UI_INIT: {
            BSP_LOGI(TAG, "Initializing UI...");
            bsp_display_lock(0);
            bsp_display_rotate(BSP_DISPLAY_ROTATION_270);
            ui_init(NULL);
            bsp_display_unlock();
            BSP_LOGI(TAG, "UI initialized");
#if BSP_CAPS_OBDCAN
            fsm_set_state(&app_fsm, STATE_OBDCAN_INIT, true);
#else
            fsm_set_state(&app_fsm, STATE_SYSTEM_ERROR, true);
#endif
            break;
        }
#if BSP_CAPS_OBDCAN
        case STATE_OBDCAN_INIT: {
            BSP_LOGI(TAG, "Initializing OBDCAN driver...");
            if ((err = bsp_obdcan_init()) == ESP_OK) {
                BSP_LOGI(TAG, "OBDCAN driver initialized");
                fsm_set_state(&app_fsm, STATE_WAIT_FOR_INIT, true);
            } else {
                BSP_LOGW(TAG, "OBDCAN driver init failed (%s). Retrying...", obdcan_err_to_name(err));
                fsm_set_delay(&app_fsm, FSM_RETRY_RATE);
            }
            break;
        }
#endif
        case STATE_WAIT_FOR_INIT: {
            // Wait for LVGL to finish initialization
            if (fsm_state_age_ms(&app_fsm) > FSM_SYSTEM_INIT_RATE) {
#if BSP_CAPS_LIGHT_SENSOR
                if (backlight_task_handle == NULL) {
                    xTaskCreate(auto_backlight_task, "backlight_task", 4096, NULL, 2, &backlight_task_handle);
                }
#else
                bsp_display_brightness_update(100);
#endif
#if BSP_CAPS_OBDCAN
                fsm_set_state(&app_fsm, STATE_VEHICLE_CHECK, true);
#else
                fsm_set_state(&app_fsm, STATE_SYSTEM_ERROR, true);
#endif
            } else {
                fsm_set_delay(&app_fsm, FSM_RETRY_RATE);
            }
            break;
        }
#if BSP_CAPS_OBDCAN
        case STATE_VEHICLE_CHECK: {
            BSP_LOGI(TAG, "Checking vehicle connection...");
            if ((err = bsp_obdcan_read_pids_supported()) == ESP_OK) {
                BSP_LOGI(TAG, "Supported PIDs read");
                fsm_set_state(&app_fsm, STATE_VEHICLE_POLL, true);
            } else {
                uint32_t age_ms = fsm_state_age_ms(&app_fsm);
                if (age_ms > FSM_ENTER_SLEEP_RATE) {
                    fsm_set_state(&app_fsm, STATE_SYSTEM_ENTER_SLEEP, true);
                    BSP_LOGW(TAG, "Failed to read supported PIDs (%s). Entering sleep...", obdcan_err_to_name(err));
                    break;
                } else {
                    BSP_LOGW(TAG, "Failed to read supported PIDs (%s). Retrying with timeout in %u...", obdcan_err_to_name(err), FSM_ENTER_SLEEP_RATE - age_ms);
                    fsm_set_delay(&app_fsm, FSM_RETRY_RATE);
                }
            }
            break;
        }
        case STATE_VEHICLE_POLL: {
            fsm_set_delay(&app_fsm, FSM_VEHICLE_POLLING_RATE);
            BSP_LOGI(TAG, "Polling vehicle data...");
            if ((err = bsp_obdcan_read_all(&obdcan_data)) != ESP_OK) {
                if (fsm_state_age_ms(&app_fsm) > FSM_ENTER_SLEEP_RATE) {
                    fsm_set_state(&app_fsm, STATE_SYSTEM_ENTER_SLEEP, true);
                    BSP_LOGW(TAG, "OBDCAN read failed (%s). Entering sleep...", obdcan_err_to_name(err));
                    break;
                }
                BSP_LOGW(TAG, "OBDCAN read failed (%s), remaining %u", obdcan_err_to_name(err), FSM_ENTER_SLEEP_RATE - fsm_state_age_ms(&app_fsm));
            }
            fsm_set_state(&app_fsm, STATE_UI_UPDATE, (err == ESP_OK));
            break;
        }
#endif
        case STATE_UI_UPDATE: {
            BSP_LOGI(TAG, "Updating UI...");
            bsp_display_lock(0);
            ui_set_vehicle_speed(obdcan_data.speed);
            ui_set_vehicle_rpm(obdcan_data.rpm);
            bsp_display_unlock();
            fsm_set_state(&app_fsm, STATE_VEHICLE_POLL, false);
            break;
        }
        case STATE_SYSTEM_ENTER_SLEEP: {
            BSP_LOGI(TAG, "System entering sleep mode...");
#if BSP_CAPS_LIGHT_SENSOR
            if (backlight_task_handle != NULL) {
                vTaskDelete(backlight_task_handle);
                backlight_task_handle = NULL;
                BSP_LOGI(TAG, "Backlight task deleted");
            }
#endif
            if ((err = bsp_display_enter_sleep()) != ESP_OK) {
                BSP_LOGW(TAG, "Display sleep failed: %s", esp_err_to_name(err));
            } else {
                BSP_LOGI(TAG, "Display successfully entered sleep mode");
            }

            if ((err = bsp_light_sensor_enter_sleep()) != ESP_OK) {
                BSP_LOGW(TAG, "Light sensor sleep failed: %s", esp_err_to_name(err));
            } else {
                BSP_LOGI(TAG, "Light sensor successfully entered sleep mode");
            }

            if ((err = bsp_obdcan_enter_sleep_with_wakeup_source()) != ESP_OK) {
                BSP_LOGW(TAG, "OBDCAN sleep failed: %s", esp_err_to_name(err));
            } else {
                BSP_LOGI(TAG, "OBDCAN successfully entered sleep mode");
            }

            if (err == ESP_OK) {
#if 1
                fsm_set_state(&app_fsm, STATE_SYSTEM_IDLE, true);
#else
                err = bsp_pwr_mgt_deep_sleep_start();
#endif
            }
            if (err != ESP_OK) {
                fsm_set_state(&app_fsm, STATE_SYSTEM_ERROR, true);
            }
            break;
        }
        case STATE_SYSTEM_IDLE: {
            BSP_LOGI(TAG, "System is idle, waiting for events...");
            fsm_set_delay(&app_fsm, FSM_RETRY_RATE);
            break;
        }
        case STATE_SYSTEM_ERROR: {
            esp_restart();
            break;
        }
        default:
            break;
        }
        fsm_wait_until_next(&app_fsm);
    }
}
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "bsp/esp-bsp.h"
#include "ui.h"

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 3
#endif

#include "bsp/log.h"

#if BSP_LOG_LEVEL
static const char* TAG = "myhud_task";
#endif

/* --- Connection Phase (Slow & Patient) --- */
#define CHECK_CONNECTION_TIMEOUT_MS 10000 // Give ECU 10s to wake up
#define RETRY_RATE_MS               500 // Retry twice per second (2Hz)
/* --- Active Polling Phase (Fast & Responsive) --- */
#define VEHICLE_POLLING_RATE_MS    200 // 5Hz Data Refresh
#define VEHICLE_POLLING_TIMEOUT_MS 10000 // Go to sleep if no data for 10s
/* --- UI & Peripherals (Smooth & Fluid) --- */
#define UI_UPDATING_RATE_MS         16 // 60 FPS (Much smoother for Gauges)
#define BRIGHTNESS_UPDATING_RATE_MS 200 // 5Hz is enough for eyes to adjust

static void enter_deep_sleep(void);

#if BSP_CAPS_OBDCAN

static obdcan_data_t shared_obdcan_data = { 0 };
static SemaphoreHandle_t obdcan_data_mutex = NULL;

static TaskHandle_t vehicle_polling_data_task_handle = NULL;
static TaskHandle_t ui_updating_task_handle = NULL;

/**
 * @brief OBD Polling Task (Producer)
 * Core 1: Dedicated to CAN timing to avoid UI-induced jitter.
 */
static void vehicle_polling_data_task(void* pvParameters)
{
    esp_err_t err;

    obdcan_data_t local_read = { 0 };
    uint32_t last_success_ms = esp_log_timestamp();

    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xFrequency = pdMS_TO_TICKS(VEHICLE_POLLING_RATE_MS);

    while (1) {
        if ((err = bsp_obdcan_read_all(&local_read)) == ESP_OK) {
            last_success_ms = esp_log_timestamp();

            BSP_LOGI(TAG, "OBD Data: RPM=%ld, Speed=%ld km/h, VBAT=%d mV, Coolant=%d degC", local_read.rpm, local_read.speed, local_read.vbat_mv, local_read.coolant_temp);

            if (xSemaphoreTake(obdcan_data_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                shared_obdcan_data = local_read;
                xSemaphoreGive(obdcan_data_mutex);
            }
        } else {
            uint32_t elapsed_ms = esp_log_timestamp() - last_success_ms;
            BSP_LOGW(TAG, "OBDCAN read failed (%s), elapsed %u ms", obdcan_err_to_name(err), elapsed_ms);
            if (elapsed_ms > VEHICLE_POLLING_TIMEOUT_MS) {
                enter_deep_sleep();
            }
        }
        vTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

/**
 * @brief UI Updating Task (Consumer)
 * Core 0: Handles LVGL and display rendering.
 */
static void ui_updating_task(void* pvParameters)
{
    obdcan_data_t snap = { 0 };
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xFrequency = pdMS_TO_TICKS(UI_UPDATING_RATE_MS);

    const uint32_t brightness_divisor = BRIGHTNESS_UPDATING_RATE_MS / UI_UPDATING_RATE_MS;
    uint32_t frame_count = 0;

    while (1) {
        if (xSemaphoreTake(obdcan_data_mutex, 0) == pdTRUE) {
            snap = shared_obdcan_data;
            xSemaphoreGive(obdcan_data_mutex);
        }

        if (bsp_display_lock(UI_UPDATING_RATE_MS)) {
            ui_set_vehicle_speed(snap.speed);
            ui_set_vehicle_rpm(snap.rpm);
            ui_flush();
            bsp_display_unlock();
        }

        if (++frame_count >= brightness_divisor) {
            bsp_display_brightness_update(BSP_DISP_BRIGHTNESS_AUTO);
            frame_count = 0;
        }

        vTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

#endif

void app_main(void)
{
    esp_err_t err = ESP_OK;

#if BSP_CAPS_LIGHT_SENSOR
    BSP_LOGI(TAG, "Initializing light sensor...");
    if ((err = bsp_light_sensor_init()) != ESP_OK) {
        BSP_LOGW(TAG, "Light sensor init failed (%s).", esp_err_to_name(err));
        goto __error;
    }
#endif

#if BSP_CAPS_DISPLAY
    BSP_LOGI(TAG, "Initializing display...");
    if ((err = bsp_display_init()) != ESP_OK) {
        BSP_LOGW(TAG, "Display init failed (%s).", esp_err_to_name(err));
        goto __error;
    }

    BSP_LOGI(TAG, "Initializing UI...");
    bsp_display_lock(0);
    bsp_display_rotate(BSP_DISPLAY_ROTATION_270);
    ui_init(NULL);
    bsp_display_unlock();

    // Waiting for LVGL to complete initialization
    vTaskDelay(pdMS_TO_TICKS(500));

#if BSP_CAPS_LIGHT_SENSOR
    bsp_display_brightness_update(BSP_DISP_BRIGHTNESS_AUTO);
#else
    bsp_display_brightness_update(100);
#endif
#endif

#if BSP_CAPS_OBDCAN
    BSP_LOGI(TAG, "Initializing OBDCAN driver...");
    if ((err = bsp_obdcan_init()) != ESP_OK) {
        BSP_LOGW(TAG, "OBDCAN driver init failed (%s).", obdcan_err_to_name(err));
        goto __error;
    }

    BSP_LOGI(TAG, "Connecting to ECU...");
    uint32_t start_time = esp_log_timestamp();
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xRetryPeriod = pdMS_TO_TICKS(RETRY_RATE_MS);
    obdcan_data_t local_read = { 0 };
    while ((err = bsp_obdcan_read_pids_supported()) != ESP_OK) {
        if ((esp_log_timestamp() - start_time) > CHECK_CONNECTION_TIMEOUT_MS) {
            BSP_LOGE(TAG, "ECU Connection Timeout.");
            enter_deep_sleep();
            return;
        }
        if (bsp_obdcan_read_battery_voltage(&local_read) == ESP_OK) {
            if (bsp_display_lock(0)) {
                ui_set_vehicle_speed(local_read.vbat_mv / 100);
                bsp_display_unlock();
            }
        }
        BSP_LOGW(TAG, "Retrying ECU connection... (%s)", obdcan_err_to_name(err));
        vTaskDelayUntil(&xLastWakeTime, xRetryPeriod);
    }
    BSP_LOGI(TAG, "ECU connected successfully.");

    // Prepare Shadow Buffer Mutex
    obdcan_data_mutex = xSemaphoreCreateMutex();
    if (obdcan_data_mutex == NULL) {
        BSP_LOGE(TAG, "Mutex creation failed");
        goto __error;
    }

    // Priority 5 on Core 1 for precise CAN timing
    xTaskCreatePinnedToCore(vehicle_polling_data_task, "OBD_PROC", 4096, NULL, 5, &vehicle_polling_data_task_handle, 1);
    // Priority 2 on Core 0 for UI/Graphics
    xTaskCreatePinnedToCore(ui_updating_task, "UI_RENDER", 8192, NULL, 2, &ui_updating_task_handle, 0);
#endif

    return;

__error:
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
}

static void enter_deep_sleep(void)
{
    esp_err_t err = ESP_OK;

    BSP_LOGI(TAG, "Entering Sleep Mode...");

#if BSP_CAPS_DISPLAY

    vTaskDelay(pdMS_TO_TICKS(1000));

    if ((err = bsp_display_enter_sleep()) != ESP_OK) {
        BSP_LOGW(TAG, "Display sleep failed: %s", esp_err_to_name(err));
    } else {
        BSP_LOGI(TAG, "Display successfully entered sleep mode");
    }
#endif

#if BSP_CAPS_LIGHT_SENSOR
    if ((err = bsp_light_sensor_enter_sleep()) != ESP_OK) {
        BSP_LOGW(TAG, "Light sensor sleep failed: %s", esp_err_to_name(err));
    } else {
        BSP_LOGI(TAG, "Light sensor successfully entered sleep mode");
    }
#endif

#if BSP_CAPS_OBDCAN
    if ((err = bsp_obdcan_enter_sleep_with_wakeup_source()) != ESP_OK) {
        BSP_LOGW(TAG, "OBDCAN sleep failed: %s", esp_err_to_name(err));
    } else {
        BSP_LOGI(TAG, "OBDCAN successfully entered sleep mode");
    }
#endif

    if (err == ESP_OK) {
#if 0 // For testing only
        if (ui_updating_task_handle) {
            BSP_LOGI(TAG, "ui_updating_task: DELETING");
            vTaskDelete(ui_updating_task_handle);
            ui_updating_task_handle = NULL;
            BSP_LOGI(TAG, "ui_updating_task: STOPPED");
        }
        if (obdcan_data_mutex) {
            vSemaphoreDelete(obdcan_data_mutex);
            obdcan_data_mutex = NULL;
        }

        if (vehicle_polling_data_task_handle) {
            TaskHandle_t self = vehicle_polling_data_task_handle;
            vehicle_polling_data_task_handle = NULL;

            // This is the absolute last line this task will ever execute
            vTaskDelete(self);
        }
        while (1) {
            vTaskDelay(portMAX_DELAY);
        }
#else
        bsp_pwr_mgt_deep_sleep_start();
#endif
    }
}
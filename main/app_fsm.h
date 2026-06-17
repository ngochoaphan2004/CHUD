#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_system.h"

typedef enum {
    STATE_SENSOR_INIT = 0,
    STATE_DISPLAY_INIT,
    STATE_UI_INIT,
    STATE_OBDCAN_INIT,

    STATE_WAIT_FOR_INIT,

    STATE_VEHICLE_CHECK,
    STATE_VEHICLE_POLL,

    STATE_UI_UPDATE,

    STATE_SYSTEM_ENTER_SLEEP,
    STATE_SYSTEM_IDLE,
    STATE_SYSTEM_ERROR,
} app_state_t;

typedef struct {
    app_state_t current_state;
    TickType_t exe_tick;
    TickType_t age_start_tick;
} app_fsm_ctx_t;

// --- Functional Accessors ---

static inline app_state_t fsm_get_state(app_fsm_ctx_t* fsm)
{
    return fsm->current_state;
}

static inline void fsm_set_state(app_fsm_ctx_t* fsm, app_state_t next, bool reset_age)
{
    fsm->current_state = next;
    if (reset_age) {
        fsm->age_start_tick = xTaskGetTickCount();
    }
}

// --- Timing Helpers ---

static inline void fsm_init(app_fsm_ctx_t* fsm, app_state_t initial_state)
{
    fsm->exe_tick = xTaskGetTickCount();
    fsm_set_state(fsm, initial_state, true);
}

static inline void fsm_set_delay(app_fsm_ctx_t* fsm, uint32_t interval_ms)
{
    fsm->exe_tick += pdMS_TO_TICKS(interval_ms);
}

static inline void fsm_wait_until_next(app_fsm_ctx_t* fsm)
{
    TickType_t now = xTaskGetTickCount();
    if (fsm->exe_tick > now) {
        vTaskDelay(fsm->exe_tick - now);
    } else {
        vTaskDelay(1);
        fsm->exe_tick = xTaskGetTickCount();
    }
}

static inline uint32_t fsm_state_age_ms(app_fsm_ctx_t* fsm)
{
    return pdTICKS_TO_MS(xTaskGetTickCount() - fsm->age_start_tick);
}

/*
static inline void fsm_next_state_in(app_fsm_ctx_t* fsm, app_state_t next, uint32_t delay_ms, bool reset_age)
{
    TickType_t now = xTaskGetTickCount();
    fsm->exe_tick = now + pdMS_TO_TICKS(delay_ms);
    if (reset_age) {
        fsm->age_start_tick = now;
    }
    fsm->current_state = next;
}

static inline void fsm_next_state_periodic(app_fsm_ctx_t* fsm, app_state_t next, uint32_t interval_ms)
{
    TickType_t now = xTaskGetTickCount();
    TickType_t interval_ticks = pdMS_TO_TICKS(interval_ms);

    fsm->exe_tick += interval_ticks;

    if ((TickType_t)(now - fsm->exe_tick) < (portMAX_DELAY / 2)) {
        fsm->exe_tick = now;
    }

    fsm->current_state = next;
}

static inline void fsm_next_state(app_fsm_ctx_t* fsm, app_state_t next)
{
    fsm->exe_tick = fsm->age_start_tick = xTaskGetTickCount();
    fsm->current_state = next;
}

static inline void fsm_retry_in(app_fsm_ctx_t* fsm, uint32_t delay_ms)
{
    fsm->exe_tick = xTaskGetTickCount() + pdMS_TO_TICKS(delay_ms);
}

static inline void fsm_retry_periodic(app_fsm_ctx_t* fsm, uint32_t interval_ms)
{
    TickType_t now = xTaskGetTickCount();
    TickType_t interval_ticks = pdMS_TO_TICKS(interval_ms);

    fsm->exe_tick += interval_ticks;

    if ((TickType_t)(now - fsm->exe_tick) < (portMAX_DELAY / 2)) {
        fsm->exe_tick = now;
    }
}

static inline uint32_t fsm_state_age_ms(const app_fsm_ctx_t* fsm)
{
    return pdTICKS_TO_MS(xTaskGetTickCount() - fsm->age_start_tick);
}

static inline void fsm_wait_until_next(app_fsm_ctx_t* fsm)
{
    TickType_t now = xTaskGetTickCount();
    if (fsm->exe_tick > now) {
        vTaskDelay(fsm->exe_tick - now);
    } else {
        vTaskDelay(1);
        fsm->exe_tick = xTaskGetTickCount();
    }
}
*/

#ifdef __cplusplus
}
#endif

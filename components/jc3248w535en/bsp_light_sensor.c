#include "bsp/jc3248w535en.h"
#include "bsp_adc.h"

#include "driver/gpio.h"

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 0
#endif

#include "bsp/log.h"

#if BSP_CAPS_LIGHT_SENSOR

#if BSP_LOG_LEVEL
// static const char* TAG = "bsp_light_sensor";
#endif

esp_err_t bsp_light_sensor_init(void)
{
#if defined(BSP_LIGHT_SENSOR_PWR)
    gpio_config_t io_conf = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << BSP_LIGHT_SENSOR_PWR),
        .intr_type = GPIO_INTR_DISABLE,
        .pull_down_en = 0,
        .pull_up_en = 0,
    };
    gpio_config(&io_conf);
    gpio_set_level(BSP_LIGHT_SENSOR_PWR, 1);
#endif // BSP_LIGHT_SENSOR_PWR
    return bsp_adc_init(BSP_LIGHT_SENSOR_AIN);
}

esp_err_t bsp_light_sensor_deinit(void)
{
#if defined(BSP_LIGHT_SENSOR_PWR)
    gpio_set_level(BSP_LIGHT_SENSOR_PWR, 0);
    gpio_reset_pin(BSP_LIGHT_SENSOR_PWR);
#endif // BSP_LIGHT_SENSOR_PWR
    return bsp_adc_deinit(BSP_LIGHT_SENSOR_AIN);
}

inline esp_err_t bsp_light_sensor_enter_sleep(void)
{
    return bsp_light_sensor_deinit();
}

inline esp_err_t bsp_light_sensor_exit_sleep(void)
{
    return bsp_light_sensor_init();
}

inline esp_err_t bsp_light_sensor_read(int* value_mv)
{
    return bsp_adc_read(BSP_LIGHT_SENSOR_AIN, value_mv);
}

inline esp_err_t bsp_light_sensor_read_ema(void* ema_filter, int alpha, int alpha_factor)
{
    return bsp_adc_read_ema(BSP_LIGHT_SENSOR_AIN, ema_filter, alpha, alpha_factor);
}

#endif // BSP_CAPS_LIGHT_SENSOR
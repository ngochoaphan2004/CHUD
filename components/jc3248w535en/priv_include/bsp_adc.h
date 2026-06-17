#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_check.h"

#include "driver/gpio.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"

typedef struct {
    gpio_num_t gpio;
    adc_unit_t unit;
    adc_channel_t channel;
} bsp_adc_gpio_map_t;

typedef struct {
    uint16_t value_mv;
    uint8_t initialized;
} bsp_adc_ema_filter_t;

bool bsp_adc_find_channel(gpio_num_t gpio, adc_unit_t* unit, adc_channel_t* channel, void** ctx);

esp_err_t bsp_adc_init(gpio_num_t gpio_num);
esp_err_t bsp_adc_deinit(gpio_num_t gpio_num);

esp_err_t bsp_adc_read(gpio_num_t gpio_num, int* value_mv);

esp_err_t bsp_adc_read_ema(gpio_num_t gpio_num, bsp_adc_ema_filter_t* ema_filter, int alpha, int alpha_factor);

#ifdef __cplusplus
}
#endif
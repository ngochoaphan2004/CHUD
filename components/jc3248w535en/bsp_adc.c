#include "sdkconfig.h"

#include "bsp/jc3248w535en.h"
#include "bsp_adc.h"

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 0
#endif

#include "bsp/log.h"

#if BSP_LOG_LEVEL
static const char* TAG = "bsp_adc";
#endif

#if CONFIG_IDF_TARGET_ESP32S3
static const bsp_adc_gpio_map_t bsp_adc_gpio_map[] = {
    // ADC1
    { GPIO_NUM_1, ADC_UNIT_1, ADC_CHANNEL_0 },
    { GPIO_NUM_2, ADC_UNIT_1, ADC_CHANNEL_1 },
    { GPIO_NUM_3, ADC_UNIT_1, ADC_CHANNEL_2 },
    { GPIO_NUM_4, ADC_UNIT_1, ADC_CHANNEL_3 },
    { GPIO_NUM_5, ADC_UNIT_1, ADC_CHANNEL_4 },
    { GPIO_NUM_6, ADC_UNIT_1, ADC_CHANNEL_5 },
    { GPIO_NUM_7, ADC_UNIT_1, ADC_CHANNEL_6 },
    { GPIO_NUM_8, ADC_UNIT_1, ADC_CHANNEL_7 },
    { GPIO_NUM_9, ADC_UNIT_1, ADC_CHANNEL_8 },
    { GPIO_NUM_10, ADC_UNIT_1, ADC_CHANNEL_9 },

    // ADC2
    { GPIO_NUM_11, ADC_UNIT_2, ADC_CHANNEL_0 },
    { GPIO_NUM_12, ADC_UNIT_2, ADC_CHANNEL_1 },
    { GPIO_NUM_13, ADC_UNIT_2, ADC_CHANNEL_2 },
    { GPIO_NUM_14, ADC_UNIT_2, ADC_CHANNEL_3 },
    { GPIO_NUM_15, ADC_UNIT_2, ADC_CHANNEL_4 },
    { GPIO_NUM_16, ADC_UNIT_2, ADC_CHANNEL_5 },
    { GPIO_NUM_17, ADC_UNIT_2, ADC_CHANNEL_6 },
    { GPIO_NUM_18, ADC_UNIT_2, ADC_CHANNEL_7 },
    { GPIO_NUM_19, ADC_UNIT_2, ADC_CHANNEL_8 },
    { GPIO_NUM_20, ADC_UNIT_2, ADC_CHANNEL_9 },
};
#else
static const bsp_adc_gpio_map_t bsp_adc_gpio_map[] = {}
#endif

typedef struct {
    uint16_t cfg_channels;
    adc_oneshot_unit_handle_t handle;
    adc_cali_handle_t cali_handle;
} bsp_adc_ctx_t;

static bsp_adc_ctx_t bsp_adc_ctx[SOC_ADC_PERIPH_NUM];

bool bsp_adc_find_channel(gpio_num_t gpio, adc_unit_t* unit, adc_channel_t* channel, void** ctx)
{
    for (size_t i = 0; i < sizeof(bsp_adc_gpio_map) / sizeof(bsp_adc_gpio_map[0]); i++) {
        if (bsp_adc_gpio_map[i].gpio == gpio) {
            *unit = bsp_adc_gpio_map[i].unit;
            *channel = bsp_adc_gpio_map[i].channel;
            if (ctx != NULL) {
                *ctx = &bsp_adc_ctx[*unit];
            }
            return true;
        }
    }
    return false;
}

esp_err_t bsp_adc_init(gpio_num_t gpio_num)
{
    esp_err_t err;

    adc_unit_t unit;
    adc_channel_t channel;
    bsp_adc_ctx_t* ctx;

    if (!bsp_adc_find_channel(gpio_num, &unit, &channel, (void**)&ctx))
        return ESP_ERR_NOT_SUPPORTED;

    if (ctx->cfg_channels & (1 << channel))
        return ESP_OK;

    if (ctx->handle == NULL) {
        adc_oneshot_unit_init_cfg_t unit_init_cfg = {
            .unit_id = unit,
        };
        if ((err = adc_oneshot_new_unit(&unit_init_cfg, &ctx->handle)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to create ADC%d oneshot unit: %s", unit + 1, esp_err_to_name(err));
            return err;
        }
    }

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if ((err = adc_oneshot_config_channel(ctx->handle, channel, &chan_cfg)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to configure channel ADC%d.%d: %s", unit + 1, channel, esp_err_to_name(err));
        goto __error;
    }

    ctx->cfg_channels |= (1 << channel);

    bool calibrated = ctx->cali_handle != NULL;

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    if (!calibrated) {
        adc_cali_curve_fitting_config_t cali_config = {
            .unit_id = unit,
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_cali_create_scheme_curve_fitting(&cali_config, &ctx->cali_handle) == ESP_OK) {
            calibrated = true;
            BSP_LOGI(TAG, "ADC%d.%d calibrated with curve fitting", unit + 1, channel);
        }
    }
#endif // ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED

#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    if (!calibrated) {
        adc_cali_line_fitting_config_t cali_config = {
            .unit_id = unit,
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_cali_create_scheme_line_fitting(&cali_config, &ctx->cali_handle) == ESP_OK) {
            calibrated = true;
            BSP_LOGI(TAG, "ADC%d.%d calibrated with line fitting", unit + 1, channel);
        }
    }
#endif // ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED

    BSP_LOGI(TAG, "ADC%d.%d (GPIO%d) initialized", unit + 1, channel, gpio_num);

    return ESP_OK;

__error:
    if (ctx->handle && ctx->cfg_channels == 0) {
        adc_oneshot_del_unit(ctx->handle);
        ctx->handle = NULL;

        if (ctx->cali_handle) {
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
            adc_cali_delete_scheme_curve_fitting(ctx->cali_handle);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
            adc_cali_delete_scheme_line_fitting(ctx->cali_handle);
#endif
            ctx->cali_handle = NULL;
        }
    }
    return err;
}

esp_err_t bsp_adc_deinit(gpio_num_t gpio_num)
{
    adc_unit_t unit;
    adc_channel_t channel;
    bsp_adc_ctx_t* ctx;

    if (!bsp_adc_find_channel(gpio_num, &unit, &channel, (void**)&ctx))
        return ESP_ERR_NOT_SUPPORTED;

    if (ctx->handle == NULL)
        return ESP_ERR_INVALID_STATE;

    ctx->cfg_channels &= ~(1 << channel);

    if (ctx->cfg_channels == 0) {
        adc_oneshot_del_unit(ctx->handle);
        ctx->handle = NULL;

        if (ctx->cali_handle) {
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
            adc_cali_delete_scheme_curve_fitting(ctx->cali_handle);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
            adc_cali_delete_scheme_line_fitting(ctx->cali_handle);
#endif
            ctx->cali_handle = NULL;
        }
        BSP_LOGI(TAG, "ADC%d fully deinitialized", unit + 1);
    } else {
        BSP_LOGI(TAG, "ADC%d channel %d (GPIO%d) released", unit + 1, channel, gpio_num);
    }

    return ESP_OK;
}

esp_err_t bsp_adc_read(gpio_num_t gpio_num, int* value_mv)
{
    adc_unit_t unit;
    adc_channel_t channel;
    bsp_adc_ctx_t* ctx;

    if (!bsp_adc_find_channel(gpio_num, &unit, &channel, (void**)&ctx))
        return ESP_ERR_NOT_SUPPORTED;

    if (ctx->handle == NULL || (ctx->cfg_channels & (1 << channel)) == 0)
        return ESP_ERR_INVALID_STATE;

    int raw = 0;
    esp_err_t err = adc_oneshot_read(ctx->handle, channel, &raw);
    if (err != ESP_OK)
        return err;

    if (ctx->cali_handle) {
        int voltage_mv;
        if (adc_cali_raw_to_voltage(ctx->cali_handle, raw, &voltage_mv) == ESP_OK)
            *value_mv = voltage_mv;
        else
            *value_mv = raw; // fallback
    } else {
        *value_mv = raw; // no calibration
    }

    return ESP_OK;
}

esp_err_t bsp_adc_read_ema(gpio_num_t gpio_num, bsp_adc_ema_filter_t* ema_filter, int alpha, int alpha_factor)
{
    int value_mv = 0;
    esp_err_t err;
    if ((err = bsp_adc_read(gpio_num, &value_mv)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to read voltage of GPIO%d: %s", gpio_num, esp_err_to_name(err));
        return err;
    }

    if (alpha < 0)
        alpha = 0;
    if (alpha > alpha_factor)
        alpha = alpha_factor;

    if (!ema_filter->initialized) {
        ema_filter->value_mv = value_mv;
        ema_filter->initialized = true;
    } else {
        // EMA(t) = (α * x(t) + (αf - α) * x(t-1)) / αf, with α = 0 .. αf
        ema_filter->value_mv = (alpha * value_mv + (alpha_factor - alpha) * ema_filter->value_mv + (alpha_factor / 2)) / alpha_factor;
    }

    BSP_LOGI(TAG, "GPIO%d voltage = %d mV, EMA = %d mV", gpio_num, value_mv, ema_filter->value_mv);
    return ESP_OK;
}
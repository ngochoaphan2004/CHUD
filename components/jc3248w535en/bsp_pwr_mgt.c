#include "bsp/jc3248w535en.h"

#include "esp_sleep.h"
#include "ulp_riscv.h"

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 0
#endif

#include "bsp/log.h"

#if BSP_LOG_LEVEL
static const char* TAG = "bsp_pwr_mgt";
#endif

#if BSP_CAPS_VBAT_WAKEUP

extern const uint8_t ulp_main_bin_start[] asm("_binary_ulp_main_bin_start");
extern const uint8_t ulp_main_bin_end[] asm("_binary_ulp_main_bin_end");

extern bsp_pwr_mgt_ctx_t ulp_ctx;

#endif

static bsp_pwr_mgt_ctx_t bsp_pwr_mgt_ctx = { 0 };

inline void bsp_pwr_mgt_set_adc_wakeup_source(uint8_t adc_id, uint8_t adc_channel)
{
    bsp_pwr_mgt_ctx.adc_id = adc_id;
    bsp_pwr_mgt_ctx.adc_channel = adc_channel;
}

esp_err_t bsp_pwr_mgt_deep_sleep_start(void)
{
    esp_err_t err = ESP_OK;

#if BSP_CAPS_VBAT_WAKEUP
    if ((err = ulp_riscv_load_binary(ulp_main_bin_start, (ulp_main_bin_end - ulp_main_bin_start))) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to load RISCV binary: %s", esp_err_to_name(err));
        return err;
    }

    if ((err = ulp_set_wakeup_period(0, BSP_ULP_WAKEUP_PERIOD)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to set wakeup period: %s", esp_err_to_name(err));
        return err;
    }

    if (bsp_pwr_mgt_ctx.adc_info > 0) {
        ulp_ctx.adc_info = bsp_pwr_mgt_ctx.adc_info;
        BSP_LOGI(TAG, "Initializing ADC%d.%d(0x%04X) as wakeup source, threshold(%u)", ulp_ctx.adc_id, ulp_ctx.adc_channel, ulp_ctx.adc_info, BSP_ULP_ADC_WAKEUP_THRESHOLD);
    }

    if ((err = ulp_riscv_run()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to start ULP: %s", esp_err_to_name(err));
        return err;
    }

    if ((err = esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to keep RTC peripherals powered: %s", esp_err_to_name(err));
        return err;
    }
    if ((err = esp_sleep_enable_ulp_wakeup()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to enable ULP wakeup: %s", esp_err_to_name(err));
        return err;
    }
    BSP_LOGI(TAG, "ULP wakeup enabled, entering deep sleep...");
#endif

    esp_deep_sleep_start();

    return err;
}
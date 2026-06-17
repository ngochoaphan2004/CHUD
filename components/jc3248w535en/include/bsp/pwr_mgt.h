#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint32_t adc_raw;
    union {
        struct
        {
            uint8_t adc_channel; // ADC channel number
            uint8_t adc_id; // ADC unit (0 = ADC1, 1 = ADC2)
        };
        uint16_t adc_info; // Packed form: [id << 8 | channel]
    };

} bsp_pwr_mgt_ctx_t;

void bsp_pwr_mgt_set_adc_wakeup_source(uint8_t adc_id, uint8_t adc_channel);

esp_err_t bsp_pwr_mgt_deep_sleep_start(void);

#ifdef __cplusplus
}
#endif
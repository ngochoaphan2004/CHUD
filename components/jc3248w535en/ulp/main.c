#include "bsp/jc3248w535en.h"

#include "ulp_riscv_adc_ulp_core.h"
#include "ulp_riscv_utils.h"

volatile bsp_pwr_mgt_ctx_t ctx;

int main(void)
{
    if (ctx.adc_info > 0) {

        ctx.adc_raw = ulp_riscv_adc_read_channel(ctx.adc_id, ctx.adc_channel);

        if (ctx.adc_raw >= BSP_ULP_ADC_WAKEUP_THRESHOLD) {
            ulp_riscv_wakeup_main_processor();
        }
    }
    return 0;
}

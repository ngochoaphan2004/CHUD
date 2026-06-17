#pragma once

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t bsp_light_sensor_init(void);
esp_err_t bsp_light_sensor_deinit(void);

esp_err_t bsp_light_sensor_enter_sleep(void);
esp_err_t bsp_light_sensor_exit_sleep(void);

esp_err_t bsp_light_sensor_read(int* value_mv);
esp_err_t bsp_light_sensor_read_ema(void* ema_filter, int alpha, int alpha_factor);

#ifdef __cplusplus
}
#endif
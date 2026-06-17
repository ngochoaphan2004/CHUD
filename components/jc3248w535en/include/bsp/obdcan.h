#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define BSP_OBDCAN_VBAT_EMA_ALPHA 25
#define BSP_OBDCAN_VBAT_EMA_ALPHA_FACTOR 100

#define ESP_ERR_OBDCAN_BASE 0x10000
#define ESP_ERR_OBDCAN_MASK 0x0FFFF

#define ESP_ERR_OBDCAN_INIT (ESP_ERR_OBDCAN_BASE | (1 << 0))
#define ESP_ERR_OBDCAN_COMM (ESP_ERR_OBDCAN_BASE | (1 << 1))
#define ESP_ERR_OBDCAN_TIMEOUT (ESP_ERR_OBDCAN_BASE | (1 << 2))
#define ESP_ERR_OBDCAN_UNSUPPORTED (ESP_ERR_OBDCAN_BASE | (1 << 3))

#define ESP_ERR_OBDCAN_VBAT (ESP_ERR_OBDCAN_BASE | (1 << 4))
#define ESP_ERR_OBDCAN_SPEED (ESP_ERR_OBDCAN_BASE | (1 << 5))
#define ESP_ERR_OBDCAN_RPM (ESP_ERR_OBDCAN_BASE | (1 << 6))
#define ESP_ERR_OBDCAN_COOLANT (ESP_ERR_OBDCAN_BASE | (1 << 7))

typedef struct
{
    uint16_t rpm;
    uint16_t max_rpm;
    uint16_t vbat_mv;
    uint8_t speed;
    int8_t coolant_temp;
} obdcan_data_t;

esp_err_t bsp_obdcan_init(void);
esp_err_t bsp_obdcan_deinit(void);

esp_err_t bsp_obdcan_enter_sleep_with_wakeup_source(void);
esp_err_t bsp_obdcan_exit_sleep(void);

esp_err_t bsp_obdcan_read_pids_supported(void);

esp_err_t bsp_obdcan_read_battery_voltage(obdcan_data_t* vehicle_data);
esp_err_t bsp_obdcan_read_vehicle_speed(obdcan_data_t* vehicle_data);
esp_err_t bsp_obdcan_read_engine_rpm(obdcan_data_t* vehicle_data);
esp_err_t bsp_obdcan_read_engine_coolant_temperature(obdcan_data_t* vehicle_data);

esp_err_t bsp_obdcan_read_all(obdcan_data_t* vehicle_data);

#ifdef __cplusplus
}
#endif
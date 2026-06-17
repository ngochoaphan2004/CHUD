#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define BSP_ELM327_UART_BAUD_RATE 38400
#define BSP_ELM327_UART_PORT_NUM 1

#define ELM327_COOLANT_TEMP_INVALID -100

typedef enum {
    ELM327_OK = 0,

    ELM327_ERR_VOLTAGE = (1 << 0),
    ELM327_ERR_SPEED = (1 << 1),
    ELM327_ERR_RPM = (1 << 2),
    ELM327_ERR_COOLANT = (1 << 3),
    ELM327_ERR_MAX_RPM = (1 << 4),

    ELM327_ERR_COMM = (1 << 5),
    ELM327_ERR_TIMEOUT = (1 << 6),
    ELM327_ERR_PARSE = (1 << 7),

    ELM327_ERR_UNSUPPORTED = (1 << 8),
    ELM327_ERR_INIT = (1 << 9),
    ELM327_ERR_NO_DATA = (1 << 10),
    ELM327_ERR_UN_CONNECT = (1 << 11),
} elm327_err_t;

typedef struct
{
    uint16_t rpm;
    uint16_t max_rpm;
    uint8_t voltage_x10;
    uint8_t speed;
    int8_t coolant_temp;
} elm327_data_t;

elm327_err_t bsp_elm327_init(void);
elm327_err_t bsp_elm327_deinit(void);

elm327_err_t bsp_elm327_initialized(void);
elm327_err_t bsp_elm327_vehicle_connected(elm327_data_t* vehicle_data);

elm327_err_t bsp_elm327_read_voltage(elm327_data_t* vehicle_data);
elm327_err_t bsp_elm327_read_vehicle_speed(elm327_data_t* vehicle_data);
elm327_err_t bsp_elm327_read_engine_rpm(elm327_data_t* vehicle_data);
elm327_err_t bsp_elm327_read_engine_coolant_temperature(elm327_data_t* vehicle_data);

elm327_err_t bsp_elm327_read_all(elm327_data_t* vehicle_data);

#ifdef __cplusplus
}
#endif
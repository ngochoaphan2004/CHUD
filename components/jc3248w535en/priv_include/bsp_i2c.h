#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_check.h"

/**************************************************************************************************
 *
 * I2C interface
 *
 * There are multiple devices connected to I2C peripheral:
 *  - LCD Touch controller
 **************************************************************************************************/
#define BSP_I2C_PORT 0
#define BSP_I2C_CLK_SPEED_HZ 400000

esp_err_t bsp_i2c_init(void);
esp_err_t bsp_i2c_deinit(void);

#ifdef __cplusplus
}
#endif
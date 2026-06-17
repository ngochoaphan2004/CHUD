#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "esp_err.h"
#include "sdkconfig.h"

/*************************************
 *  Capabilities
 *************************************/
#define BSP_CAPS(x) ((CONFIG_BSP_CAPS_##x) == 1)

#define BSP_CAPS_DISPLAY      BSP_CAPS(DISPLAY)
#define BSP_CAPS_TOUCH        BSP_CAPS(TOUCH)
#define BSP_CAPS_LIGHT_SENSOR BSP_CAPS(LIGHT_SENSOR)
#define BSP_CAPS_OBDCAN       BSP_CAPS(OBDCAN)
#define BSP_CAPS_VBAT_SEN     BSP_CAPS(VBAT_SEN)
#define BSP_CAPS_VBAT_WAKEUP  BSP_CAPS(VBAT_WAKEUP)

/*************************************
 *  Pinout
 *************************************/

/* I2C */
#define BSP_I2C_SCL (GPIO_NUM_8)
#define BSP_I2C_SDA (GPIO_NUM_4)

/* LCD */
#define BSP_LCD_QSPI_CSN (GPIO_NUM_45)
#define BSP_LCD_SQPI_SCK (GPIO_NUM_47)
#define BSP_LCD_SQPI_D0  (GPIO_NUM_21)
#define BSP_LCD_SQPI_D1  (GPIO_NUM_48)
#define BSP_LCD_SQPI_D2  (GPIO_NUM_40)
#define BSP_LCD_SQPI_D3  (GPIO_NUM_39)

#define BSP_LCD_DC  (GPIO_NUM_NC)
#define BSP_LCD_RST (GPIO_NUM_NC)
#define BSP_LCD_TE  (GPIO_NUM_38)
#define BSP_LCD_BL  (GPIO_NUM_1)

/* Touch */
#define BSP_TOUCH_RST (GPIO_NUM_NC)
#define BSP_TOUCH_INT (GPIO_NUM_3)

/* TEMT6000 */
#define BSP_LIGHT_SENSOR_AIN (GPIO_NUM_17)
#define BSP_LIGHT_SENSOR_PWR (GPIO_NUM_18)

/* ELM327 */
#define BSP_ELM327_UART_RXD (GPIO_NUM_5)
#define BSP_ELM327_UART_TXD (GPIO_NUM_6)

/* OBDCAN */
#define BSP_OBDCAN_TXD (GPIO_NUM_5)
#define BSP_OBDCAN_RXD (GPIO_NUM_6)
#define BSP_OBDCAN_STB (GPIO_NUM_15)

#define BSP_OBDCAN_VBAT_SEN (GPIO_NUM_7)

// Scale ADC millivolts (0–3100) up to VBAT domain (0~15V)
#define BSP_OBDCAN_VBAT_SCALE(mv) (((((mv) + 20) * 492) / 99 + 50) / 100 * 100)
// Convert VBAT threshold in millivolts (0~15000) to raw ADC count
#define BSP_OBDCAN_VBAT_WAKEUP_THRESHOLD_RAW(mv) (((mv) * 99 / 492 - 20) * 4095 / 3100)

// Convenience constant: raw ADC count for 12.6V threshold
#define BSP_ULP_ADC_WAKEUP_THRESHOLD (BSP_OBDCAN_VBAT_WAKEUP_THRESHOLD_RAW(12600))
#define BSP_ULP_WAKEUP_PERIOD        (1000 * 1000) // 1s

#if BSP_CAPS_DISPLAY
#include "bsp/display.h"
#endif

#if BSP_CAPS_LIGHT_SENSOR
#include "bsp/light_sensor.h"
#endif

#if BSP_CAPS_ELM327
#include "bsp/elm327.h"
#endif

#if BSP_CAPS_OBDCAN
#include "bsp/obdcan.h"
#endif

#include "bsp/pwr_mgt.h"

#ifdef __cplusplus
}
#endif
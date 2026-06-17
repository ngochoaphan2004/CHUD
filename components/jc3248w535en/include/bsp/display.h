#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BSP_DISPLAY_ROTATION_0 = 0,
    BSP_DISPLAY_ROTATION_90,
    BSP_DISPLAY_ROTATION_180,
    BSP_DISPLAY_ROTATION_270,
    BSP_DISPLAY_ROTATION_0_MIRROR,
    BSP_DISPLAY_ROTATION_90_MIRROR,
    BSP_DISPLAY_ROTATION_180_MIRROR,
    BSP_DISPLAY_ROTATION_270_MIRROR,
} bsp_display_rotation_t;

#define BSP_LCD_QSPI_NUM (SPI2_HOST)

#define ESP_LCD_COLOR_FORMAT_RGB565 (1)
#define BSP_LCD_COLOR_FORMAT (ESP_LCD_COLOR_FORMAT_RGB565)
#define BSP_LCD_BIGENDIAN (1)
#define BSP_LCD_BITS_PER_PIXEL (16)
#define BSP_LCD_COLOR_SPACE (ESP_LCD_COLOR_SPACE_RGB)

#define BSP_LCD_H_RES (320)
#define BSP_LCD_V_RES (480)

#define BSP_DISP_BRIGHTNESS_AUTO (-1)

#define BSP_DISP_BRIGHTNESS_MAX_MV 600
#define BSP_DISP_BRIGHTNESS_PERCENT_MIN 30
#define BSP_DISP_BRIGHTNESS_EMA_ALPHA 10
#define BSP_DISP_BRIGHTNESS_EMA_ALPHA_FACTOR 100

esp_err_t bsp_display_init(void);
esp_err_t bsp_display_deinit(void);

bool bsp_display_lock(uint32_t timeout_ms);
void bsp_display_unlock(void);

void bsp_display_rotate(bsp_display_rotation_t rotation);

esp_err_t bsp_display_enter_sleep(void);
esp_err_t bsp_display_exit_sleep(void);

/**
 * @param brightness_percent: 0 to 100 for manual, or BSP_DISP_BRIGHTNESS_AUTO (-1)
 */
esp_err_t bsp_display_brightness_update(int brightness_percent);

#ifdef __cplusplus
}
#endif
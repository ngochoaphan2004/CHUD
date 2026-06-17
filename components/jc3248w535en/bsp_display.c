#include "bsp/jc3248w535en.h"
#include "bsp_adc.h"
#include "bsp_i2c.h"

#include "driver/ledc.h"

#include "esp_lcd_axs15231b.h"
#include "esp_lcd_panel_commands.h"

#include "esp_lvgl_port.h"

#include "lvgl.h"

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 2
#endif

#include "bsp/log.h"

#if BSP_CAPS_DISPLAY

#define BSP_DISPLAY_BRIGHTNESS_LEDC_CHANNEL 0
#define BSP_DISPLAY_MAX_TRANSFER_SIZE       4096

#define AXS15231B_OPCODE_WRITE_CMD (0x02ULL)
#define AXS15231B_TX_CMD(cmd)      (((cmd) & 0xFF) << 8 | (AXS15231B_OPCODE_WRITE_CMD << 24))

#if BSP_LOG_LEVEL
static const char* TAG = "bsp_display";
#endif

typedef struct {
    lv_display_t* lv_disp;
    esp_lcd_panel_io_handle_t panel_io_handle;
    esp_lcd_panel_handle_t panel_handle;
#if BSP_CAPS_TOUCH
    lv_indev_t* lv_indev;
    esp_lcd_panel_io_handle_t touch_io_handle;
    esp_lcd_touch_handle_t touch_handle;
#endif // BSP_CAPS_TOUCH
} bsp_display_ctx_t;

static bsp_display_ctx_t bsp_display_ctx = { 0 };

static const axs15231b_lcd_init_cmd_t lcd_init_cmds[] = {
    { 0xBB, (uint8_t[]) { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5A, 0xA5 }, 8, 0 },
    { 0xA0, (uint8_t[]) { 0xC0, 0x10, 0x00, 0x02, 0x00, 0x00, 0x04, 0x3F, 0x20, 0x05, 0x3F, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00 }, 17, 0 },
    { 0xA2, (uint8_t[]) { 0x30, 0x3C, 0x24, 0x14, 0xD0, 0x20, 0xFF, 0xE0, 0x40, 0x19, 0x80, 0x80, 0x80, 0x20, 0xf9, 0x10, 0x02, 0xff, 0xff, 0xF0, 0x90, 0x01, 0x32, 0xA0, 0x91, 0xE0, 0x20, 0x7F, 0xFF, 0x00, 0x5A }, 31, 0 },
    { 0xD0, (uint8_t[]) { 0xE0, 0x40, 0x51, 0x24, 0x08, 0x05, 0x10, 0x01, 0x20, 0x15, 0x42, 0xC2, 0x22, 0x22, 0xAA, 0x03, 0x10, 0x12, 0x60, 0x14, 0x1E, 0x51, 0x15, 0x00, 0x8A, 0x20, 0x00, 0x03, 0x3A, 0x12 }, 30, 0 },
    { 0xA3, (uint8_t[]) { 0xA0, 0x06, 0xAa, 0x00, 0x08, 0x02, 0x0A, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x55, 0x55 }, 22, 0 },
    { 0xC1, (uint8_t[]) { 0x31, 0x04, 0x02, 0x02, 0x71, 0x05, 0x24, 0x55, 0x02, 0x00, 0x41, 0x00, 0x53, 0xFF, 0xFF, 0xFF, 0x4F, 0x52, 0x00, 0x4F, 0x52, 0x00, 0x45, 0x3B, 0x0B, 0x02, 0x0d, 0x00, 0xFF, 0x40 }, 30, 0 },
    { 0xC3, (uint8_t[]) { 0x00, 0x00, 0x00, 0x50, 0x03, 0x00, 0x00, 0x00, 0x01, 0x80, 0x01 }, 11, 0 },
    { 0xC4, (uint8_t[]) { 0x00, 0x24, 0x33, 0x80, 0x00, 0xea, 0x64, 0x32, 0xC8, 0x64, 0xC8, 0x32, 0x90, 0x90, 0x11, 0x06, 0xDC, 0xFA, 0x00, 0x00, 0x80, 0xFE, 0x10, 0x10, 0x00, 0x0A, 0x0A, 0x44, 0x50 }, 29, 0 },
    { 0xC5, (uint8_t[]) { 0x18, 0x00, 0x00, 0x03, 0xFE, 0x3A, 0x4A, 0x20, 0x30, 0x10, 0x88, 0xDE, 0x0D, 0x08, 0x0F, 0x0F, 0x01, 0x3A, 0x4A, 0x20, 0x10, 0x10, 0x00 }, 23, 0 },
    { 0xC6, (uint8_t[]) { 0x05, 0x0A, 0x05, 0x0A, 0x00, 0xE0, 0x2E, 0x0B, 0x12, 0x22, 0x12, 0x22, 0x01, 0x03, 0x00, 0x3F, 0x6A, 0x18, 0xC8, 0x22 }, 20, 0 },
    { 0xC7, (uint8_t[]) { 0x50, 0x32, 0x28, 0x00, 0xa2, 0x80, 0x8f, 0x00, 0x80, 0xff, 0x07, 0x11, 0x9c, 0x67, 0xff, 0x24, 0x0c, 0x0d, 0x0e, 0x0f }, 20, 0 },
    { 0xC9, (uint8_t[]) { 0x33, 0x44, 0x44, 0x01 }, 4, 0 },
    { 0xCF, (uint8_t[]) { 0x2C, 0x1E, 0x88, 0x58, 0x13, 0x18, 0x56, 0x18, 0x1E, 0x68, 0x88, 0x00, 0x65, 0x09, 0x22, 0xC4, 0x0C, 0x77, 0x22, 0x44, 0xAA, 0x55, 0x08, 0x08, 0x12, 0xA0, 0x08 }, 27, 0 },
    { 0xD5, (uint8_t[]) { 0x40, 0x8E, 0x8D, 0x01, 0x35, 0x04, 0x92, 0x74, 0x04, 0x92, 0x74, 0x04, 0x08, 0x6A, 0x04, 0x46, 0x03, 0x03, 0x03, 0x03, 0x82, 0x01, 0x03, 0x00, 0xE0, 0x51, 0xA1, 0x00, 0x00, 0x00 }, 30, 0 },
    { 0xD6, (uint8_t[]) { 0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE, 0x93, 0x00, 0x01, 0x83, 0x07, 0x07, 0x00, 0x07, 0x07, 0x00, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x00, 0x84, 0x00, 0x20, 0x01, 0x00 }, 30, 0 },
    { 0xD7, (uint8_t[]) { 0x03, 0x01, 0x0b, 0x09, 0x0f, 0x0d, 0x1E, 0x1F, 0x18, 0x1d, 0x1f, 0x19, 0x40, 0x8E, 0x04, 0x00, 0x20, 0xA0, 0x1F }, 19, 0 },
    { 0xD8, (uint8_t[]) { 0x02, 0x00, 0x0a, 0x08, 0x0e, 0x0c, 0x1E, 0x1F, 0x18, 0x1d, 0x1f, 0x19 }, 12, 0 },
    { 0xD9, (uint8_t[]) { 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F }, 12, 0 },
    { 0xDD, (uint8_t[]) { 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F }, 12, 0 },
    { 0xDF, (uint8_t[]) { 0x44, 0x73, 0x4B, 0x69, 0x00, 0x0A, 0x02, 0x90 }, 8, 0 },
    { 0xE0, (uint8_t[]) { 0x3B, 0x28, 0x10, 0x16, 0x0c, 0x06, 0x11, 0x28, 0x5c, 0x21, 0x0D, 0x35, 0x13, 0x2C, 0x33, 0x28, 0x0D }, 17, 0 },
    { 0xE1, (uint8_t[]) { 0x37, 0x28, 0x10, 0x16, 0x0b, 0x06, 0x11, 0x28, 0x5C, 0x21, 0x0D, 0x35, 0x14, 0x2C, 0x33, 0x28, 0x0F }, 17, 0 },
    { 0xE2, (uint8_t[]) { 0x3B, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x35, 0x44, 0x32, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0D }, 17, 0 },
    { 0xE3, (uint8_t[]) { 0x37, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x35, 0x44, 0x32, 0x0C, 0x14, 0x14, 0x36, 0x32, 0x2F, 0x0F }, 17, 0 },
    { 0xE4, (uint8_t[]) { 0x3B, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x39, 0x44, 0x2E, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0D }, 17, 0 },
    { 0xE5, (uint8_t[]) { 0x37, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x39, 0x44, 0x2E, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0F }, 17, 0 },
    { 0xA4, (uint8_t[]) { 0x85, 0x85, 0x95, 0x82, 0xAF, 0xAA, 0xAA, 0x80, 0x10, 0x30, 0x40, 0x40, 0x20, 0xFF, 0x60, 0x30 }, 16, 0 },
    { 0xA4, (uint8_t[]) { 0x85, 0x85, 0x95, 0x85 }, 4, 0 },
    { 0xBB, (uint8_t[]) { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 8, 0 },
    { 0x13, (uint8_t[]) { 0x00 }, 0, 0 },
    { 0x11, (uint8_t[]) { 0x00 }, 0, 120 },
    { 0x2C, (uint8_t[]) { 0x00, 0x00, 0x00, 0x00 }, 4, 0 },
};

/**
 * Reference: https://github.com/torvalds/linux/blob/master/drivers/video/backlight/pwm_bl.c
 */
static uint16_t cie1931(int brightness_percent)
{
    uint32_t y;
    if (brightness_percent > 8) {
        y = (brightness_percent + 16);
        y = (y * y * y * 1023) / 1560896;
    } else {
        y = (brightness_percent * 10 * 1023) / 9033;
    }
    return y;
}

static esp_err_t bsp_display_backlight_init(void)
{
    esp_err_t err = ESP_OK;
    // Setup LEDC peripheral for PWM backlight control
    const ledc_timer_config_t lcd_backlight_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = 1,
        .freq_hz = 20000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    if ((err = ledc_timer_config(&lcd_backlight_timer)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to configure LEDC timer: %s", esp_err_to_name(err));
        return err;
    }

    const ledc_channel_config_t lcd_backlight_channel = {
        .gpio_num = BSP_LCD_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = BSP_DISPLAY_BRIGHTNESS_LEDC_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = 1,
        .duty = 0,
        .hpoint = 0,
    };
    if ((err = ledc_channel_config(&lcd_backlight_channel)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to configure LEDC channel: %s", esp_err_to_name(err));
        return err;
    }
    return err;
}

static esp_err_t bsp_display_backlight_deinit(void)
{
    esp_err_t err = ESP_OK;
    if ((err = ledc_stop(LEDC_LOW_SPEED_MODE, BSP_DISPLAY_BRIGHTNESS_LEDC_CHANNEL, 0)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to stop LEDC channel: %s", esp_err_to_name(err));
        return err;
    }
    return err;
}

static esp_err_t bsp_display_lcd_deinit(void)
{
    esp_err_t err = ESP_OK;
    // Remove LVGL display
    if (bsp_display_ctx.lv_disp) {
        lvgl_port_remove_disp(bsp_display_ctx.lv_disp);
        bsp_display_ctx.lv_disp = NULL;
    }
    // Delete LCD panel
    if (bsp_display_ctx.panel_handle) {
        if ((err = esp_lcd_panel_del(bsp_display_ctx.panel_handle)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to delete LCD panel: %s", esp_err_to_name(err));
        }
        bsp_display_ctx.panel_handle = NULL;
    }
    // Delete LCD IO
    if (bsp_display_ctx.panel_io_handle) {
        if ((err = esp_lcd_panel_io_del(bsp_display_ctx.panel_io_handle)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to delete LCD IO: %s", esp_err_to_name(err));
        }
        bsp_display_ctx.panel_io_handle = NULL;
    }
    // Free SPI bus
    if ((err = spi_bus_free(BSP_LCD_QSPI_NUM)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to free SPI bus: %s", esp_err_to_name(err));
    }

    return err;
}

static esp_err_t bsp_display_lcd_init(void)
{
    if (bsp_display_ctx.lv_disp)
        return ESP_OK;

    esp_err_t err = ESP_OK;

    /* Initialize QSPI */
    const spi_bus_config_t buscfg = AXS15231B_PANEL_BUS_QSPI_CONFIG(BSP_LCD_SQPI_SCK, BSP_LCD_SQPI_D0, BSP_LCD_SQPI_D1, BSP_LCD_SQPI_D2, BSP_LCD_SQPI_D3, BSP_DISPLAY_MAX_TRANSFER_SIZE);
    if ((err = spi_bus_initialize(BSP_LCD_QSPI_NUM, &buscfg, SPI_DMA_CH_AUTO)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to initialize SPI bus: %s", esp_err_to_name(err));
        goto __error;
    }

    /* Initialize panel IO */
    const esp_lcd_panel_io_spi_config_t io_cfg = AXS15231B_PANEL_IO_QSPI_CONFIG(BSP_LCD_QSPI_CSN, NULL, NULL);
    if ((err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)BSP_LCD_QSPI_NUM, &io_cfg, &bsp_display_ctx.panel_io_handle)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to create LCD SPI panel IO: %s", esp_err_to_name(err));
        goto __error;
    }

    /* Install panel driver */
    const axs15231b_vendor_config_t vendor_config = {
        .init_cmds = lcd_init_cmds,
        .init_cmds_size = sizeof(lcd_init_cmds) / sizeof(lcd_init_cmds[0]),
        .flags = {
            .use_qspi_interface = 1,
        },
    };
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = BSP_LCD_RST,
        .rgb_ele_order = ESP_LCD_COLOR_SPACE_RGB,
        .bits_per_pixel = BSP_LCD_BITS_PER_PIXEL,
        .vendor_config = (void*)&vendor_config,
    };
    if ((err = esp_lcd_new_panel_axs15231b(bsp_display_ctx.panel_io_handle, &panel_config, &(bsp_display_ctx.panel_handle))) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to create AXS15231B LCD panel: %s", esp_err_to_name(err));
        goto __error;
    }

    esp_lcd_panel_reset(bsp_display_ctx.panel_handle);
    esp_lcd_panel_init(bsp_display_ctx.panel_handle);

    const lvgl_port_cfg_t lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    if ((err = lvgl_port_init(&lvgl_port_cfg)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to initialize LVGL port: %s", esp_err_to_name(err));
        goto __error;
    }

    /* Add LCD screen */
    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = bsp_display_ctx.panel_io_handle,
        .panel_handle = bsp_display_ctx.panel_handle,
        .buffer_size = (BSP_LCD_H_RES * BSP_LCD_V_RES),
        .double_buffer = false,
        .hres = BSP_LCD_H_RES,
        .vres = BSP_LCD_V_RES,
        .flags = {
            .buff_dma = true,
            .buff_spiram = true,
            .swap_bytes = BSP_LCD_BIGENDIAN,
            .sw_rotate = true,
            .full_refresh = true,
        },
    };
    bsp_display_ctx.lv_disp = lvgl_port_add_disp(&disp_cfg);
    if (bsp_display_ctx.lv_disp == NULL) {
        BSP_LOGE(TAG, "Failed to add LCD screen");
        goto __error;
    }

    return err;

__error:
    bsp_display_lcd_deinit();
    return err;
}

#if BSP_CAPS_TOUCH

extern i2c_master_bus_handle_t i2c_handle;

static esp_err_t bsp_display_indev_deinit(void)
{
    esp_err_t err = ESP_OK;
    // Remove LVGL input device
    if (bsp_display_ctx.lv_indev) {
        lvgl_port_remove_touch(bsp_display_ctx.lv_indev);
        bsp_display_ctx.lv_indev = NULL;
    }
    // Delete touch driver
    if (bsp_display_ctx.touch_handle) {
        if ((err = esp_lcd_touch_del(bsp_display_ctx.touch_handle)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to delete LCD touch driver: %s", esp_err_to_name(err));
        }
        bsp_display_ctx.touch_handle = NULL;
    }
    // Delete touch IO
    if (bsp_display_ctx.touch_io_handle) {
        if ((err = esp_lcd_panel_io_del(bsp_display_ctx.touch_io_handle)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to delete LCD touch IO: %s", esp_err_to_name(err));
        }
        bsp_display_ctx.touch_io_handle = NULL;
    }

    return err;
}

static esp_err_t bsp_display_indev_init(void)
{
    if (bsp_display_ctx.lv_indev)
        return ESP_OK;

    esp_err_t err = ESP_OK;

    if ((err = bsp_i2c_init()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to initialize BSP I2C: %s", esp_err_to_name(err));
        return err;
    }

    /* Initialize touch */
    const esp_lcd_panel_io_i2c_config_t tp_io_config = {
        .dev_addr = ESP_LCD_TOUCH_IO_I2C_AXS15231B_ADDRESS,
        .control_phase_bytes = 1,
        .dc_bit_offset = 0,
        .lcd_cmd_bits = 8,
        .flags = {
            .disable_control_phase = 1,
        },
        .scl_speed_hz = BSP_I2C_CLK_SPEED_HZ, // 400kHz
    };
    if ((err = esp_lcd_new_panel_io_i2c(i2c_handle, &tp_io_config, &bsp_display_ctx.touch_io_handle)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to create LCD I2C panel IO: %s", esp_err_to_name(err));
        goto __error;
    }

    esp_lcd_touch_config_t tp_cfg = {
        .x_max = BSP_LCD_H_RES,
        .y_max = BSP_LCD_V_RES,
        .rst_gpio_num = BSP_TOUCH_RST,
        .int_gpio_num = -1 /*BSP_TOUCH_INT*/,
    };
    if ((err = esp_lcd_touch_new_i2c_axs15231b(bsp_display_ctx.touch_io_handle, &tp_cfg, &bsp_display_ctx.touch_handle)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to create AXS15231B I2C touch driver: %s", esp_err_to_name(err));
        goto __error;
    }

    const lvgl_port_touch_cfg_t touch_cfg = {
        .disp = bsp_display_ctx.lv_disp,
        .handle = bsp_display_ctx.touch_handle,
    };
    bsp_display_ctx.lv_indev = lvgl_port_add_touch(&touch_cfg);
    if (bsp_display_ctx.lv_indev == NULL) {
        BSP_LOGE(TAG, "Failed to add LCD touch");
        goto __error;
    }

    return err;

__error:
    bsp_display_indev_deinit();
    return err;
}
#endif // BSP_CAPS_TOUCH

esp_err_t bsp_display_init(void)
{
    if (bsp_display_ctx.lv_disp)
        return ESP_OK;

    esp_err_t err;

    if ((err = bsp_display_backlight_init()) != ESP_OK)
        goto __error;

    if ((err = bsp_display_brightness_update(0)) != ESP_OK)
        goto __error;

    if ((err = bsp_display_lcd_init()) != ESP_OK)
        goto __error;

#if BSP_CAPS_TOUCH
    if ((err = bsp_display_indev_init()) != ESP_OK)
        goto __error;
#endif // BSP_CAPS_TOUCH

    return err;

__error:
    bsp_display_deinit();
    return err;
}

esp_err_t bsp_display_deinit(void)
{
    esp_err_t err = ESP_OK;

#if BSP_CAPS_TOUCH
    // Deinit touch input device
    if ((err = bsp_display_indev_deinit()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to deinitialize LCD touch: %s", esp_err_to_name(err));
    }
#endif

    // Deinit LCD panel
    if ((err = bsp_display_lcd_deinit()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to deinitialize LCD panel: %s", esp_err_to_name(err));
    }

    // Deinit backlight
    if ((err = bsp_display_backlight_deinit()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to deinitialize LCD backlight: %s", esp_err_to_name(err));
    }

    // Deinit LVGL port
    if ((err = lvgl_port_deinit()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to deinitialize LVGL port: %s", esp_err_to_name(err));
    }

    // Reset context
    bsp_display_ctx.lv_disp = NULL;
    bsp_display_ctx.panel_handle = NULL;
    bsp_display_ctx.panel_io_handle = NULL;
#if BSP_CAPS_TOUCH
    bsp_display_ctx.lv_indev = NULL;
    bsp_display_ctx.touch_handle = NULL;
    bsp_display_ctx.touch_io_handle = NULL;
#endif

    return err;
}

inline bool bsp_display_lock(uint32_t timeout_ms)
{
    return lvgl_port_lock(timeout_ms);
}

inline void bsp_display_unlock(void)
{
    lvgl_port_unlock();
}

void bsp_display_rotate(bsp_display_rotation_t rotation)
{
    assert(bsp_display_ctx.lv_disp != NULL);
    assert(bsp_display_ctx.panel_handle != NULL);
    switch (rotation) {
    case BSP_DISPLAY_ROTATION_0:
    case BSP_DISPLAY_ROTATION_90:
    case BSP_DISPLAY_ROTATION_180:
    case BSP_DISPLAY_ROTATION_270:
        esp_lcd_panel_mirror(bsp_display_ctx.panel_handle, false, false);
        break;
    case BSP_DISPLAY_ROTATION_0_MIRROR:
    case BSP_DISPLAY_ROTATION_180_MIRROR:
        rotation = rotation - BSP_DISPLAY_ROTATION_0_MIRROR;
        esp_lcd_panel_mirror(bsp_display_ctx.panel_handle, true, false);
        break;
    case BSP_DISPLAY_ROTATION_90_MIRROR:
    case BSP_DISPLAY_ROTATION_270_MIRROR:
        rotation = rotation - BSP_DISPLAY_ROTATION_0_MIRROR;
        esp_lcd_panel_mirror(bsp_display_ctx.panel_handle, false, true);
        break;
    default:
        return;
    }
    lv_display_set_rotation(bsp_display_ctx.lv_disp, rotation);
}

esp_err_t bsp_display_enter_sleep(void)
{
    esp_err_t err = ESP_OK;

    BSP_LOGI(TAG, "Display entering sleep mode...");

    if (bsp_display_ctx.panel_io_handle != NULL) {

        // Turn display off
        if ((err = esp_lcd_panel_io_tx_param(bsp_display_ctx.panel_io_handle, AXS15231B_TX_CMD(LCD_CMD_DISPOFF), NULL, 0)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to turn off the display: %s", esp_err_to_name(err));
            return err;
        }

        // Enter sleep mode (command 0x10)
        if ((err = esp_lcd_panel_io_tx_param(bsp_display_ctx.panel_io_handle, AXS15231B_TX_CMD(LCD_CMD_SLPIN), NULL, 0)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to enter sleep mode: %s", esp_err_to_name(err));
            return err;
        }
    }

    if ((err = bsp_display_lcd_deinit()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to deinitialize display: %s", esp_err_to_name(err));
        return err;
    }

    if ((err = bsp_display_backlight_deinit()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to deinitialize backlight: %s", esp_err_to_name(err));
        return err;
    }

#if BSP_CAPS_TOUCH
    if ((err = bsp_display_indev_deinit()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to deinitialize touch input: %s", esp_err_to_name(err));
        return err;
    }
#endif

    return err;
}

esp_err_t bsp_display_exit_sleep(void)
{
    esp_err_t err = ESP_OK;

    if ((err = bsp_display_lcd_init()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to reinitialize display: %s", esp_err_to_name(err));
        return err;
    }

    if (bsp_display_ctx.panel_io_handle) {

        // Exit sleep mode (command 0x11)
        if ((err = esp_lcd_panel_io_tx_param(bsp_display_ctx.panel_io_handle, AXS15231B_TX_CMD(LCD_CMD_SLPOUT), NULL, 0)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to exit sleep mode: %s", esp_err_to_name(err));
            return err;
        }

        // Wait for panel to stabilize (~120 ms)
        vTaskDelay(pdMS_TO_TICKS(120));

        // Turn display back on
        if ((err = esp_lcd_panel_io_tx_param(bsp_display_ctx.panel_io_handle, AXS15231B_TX_CMD(LCD_CMD_DISPON), NULL, 0)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to turn on display: %s", esp_err_to_name(err));
            return err;
        }
    }

    // Re‑enable backlight
    if ((err = bsp_display_backlight_init()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to reinitialize backlight: %s", esp_err_to_name(err));
        return err;
    }

#if BSP_CAPS_TOUCH
    // Re‑enable touch if needed
    if ((err = bsp_display_indev_init()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to reinitialize touch: %s", esp_err_to_name(err));
        return err;
    }
#endif // BSP_CAPS_TOUCH

    return err;
}

esp_err_t bsp_display_brightness_update(int brightness_percent)
{
    static int last_applied_percent = -1;

    int final_percent = 0;
    esp_err_t err;

    if (brightness_percent == BSP_DISP_BRIGHTNESS_AUTO) {
#if BSP_CAPS_LIGHT_SENSOR
        static bsp_adc_ema_filter_t ema_filter = { .value_mv = 0, .initialized = false };
        if ((err = bsp_light_sensor_read_ema(&ema_filter, BSP_DISP_BRIGHTNESS_EMA_ALPHA, BSP_DISP_BRIGHTNESS_EMA_ALPHA_FACTOR)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to read light sensor: %s", esp_err_to_name(err));
            return err;
        }
        final_percent = (ema_filter.value_mv * 100) / BSP_DISP_BRIGHTNESS_MAX_MV;
        if (final_percent < BSP_DISP_BRIGHTNESS_PERCENT_MIN)
            final_percent = BSP_DISP_BRIGHTNESS_PERCENT_MIN;
        else if (final_percent > 100)
            final_percent = 100;
#else
        return ESP_ERR_NOT_SUPPORTED;
#endif // BSP_CAPS_LIGHT_SENSOR
    } else {
        if (brightness_percent < 0)
            final_percent = 0;
        else if (brightness_percent > 100)
            final_percent = 100;
        else
            final_percent = brightness_percent;
    }

    if (final_percent == last_applied_percent)
        return ESP_OK;
    last_applied_percent = final_percent;
    if (final_percent == 0) {
        if ((err = ledc_stop(LEDC_LOW_SPEED_MODE, BSP_DISPLAY_BRIGHTNESS_LEDC_CHANNEL, 0)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to stop LEDC channel: %s", esp_err_to_name(err));
            return err;
        }
    } else {
        uint32_t duty_cycle = cie1931(final_percent);
        BSP_LOGI(TAG, "Setting brightness: %d%% (Duty: %lu)", final_percent, duty_cycle);
        if ((err = ledc_set_duty(LEDC_LOW_SPEED_MODE, BSP_DISPLAY_BRIGHTNESS_LEDC_CHANNEL, duty_cycle)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to set LEDC duty: %s", esp_err_to_name(err));
            return err;
        }
        if ((err = ledc_update_duty(LEDC_LOW_SPEED_MODE, BSP_DISPLAY_BRIGHTNESS_LEDC_CHANNEL)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to update LEDC duty: %s", esp_err_to_name(err));
            return err;
        }
    }
    return ESP_OK;
}

#endif // BSP_CAPS_DISPLAY
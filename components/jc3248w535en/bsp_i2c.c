#include "bsp_i2c.h"
#include "bsp/jc3248w535en.h"

#include "driver/i2c_master.h"

// static const char* TAG = "bsp_i2c";

i2c_master_bus_handle_t i2c_handle = NULL;

esp_err_t bsp_i2c_init(void)
{
    if (i2c_handle)
        return ESP_OK;

    /* Initilize I2C */
    const i2c_master_bus_config_t i2c_conf = {
        .i2c_port = BSP_I2C_PORT,
        .sda_io_num = BSP_I2C_SDA,
        .scl_io_num = BSP_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .flags = {
            .enable_internal_pullup = 0,
        },
    };

    return i2c_new_master_bus(&i2c_conf, &i2c_handle);
}

esp_err_t bsp_i2c_deinit(void)
{
    if (i2c_handle)
        return i2c_del_master_bus(i2c_handle);
    return ESP_OK;
}

idf_component_register(
    SRCS
        bsp_log.c
        bsp_i2c.c
        bsp_adc.c
        bsp_display.c
        bsp_light_sensor.c
        bsp_elm327.c
        bsp_obdcan.c
        bsp_pwr_mgt.c
    INCLUDE_DIRS
        include
    PRIV_INCLUDE_DIRS 
        priv_include
    PRIV_REQUIRES
        esp_adc
        esp_lvgl_port
        esp_lcd_axs15231b
    REQUIRES
        lvgl
        ulp
)

if(CONFIG_BSP_CAPS_VBAT_WAKEUP)

set(ulp_app_name ulp_main)
set(ulp_riscv_sources "ulp/main.c")
set(ulp_exp_dep_srcs bsp_pwr_mgt.c)

ulp_embed_binary(${ulp_app_name} "${ulp_riscv_sources}" "${ulp_exp_dep_srcs}")

endif()
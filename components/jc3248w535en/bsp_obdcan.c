#include "bsp/jc3248w535en.h"
#include "bsp_adc.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "ulp_adc.h"

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 2
#endif

#include "bsp/log.h"

// #define BSP_CAPS_OBDCAN_EMULATOR 1

#if BSP_CAPS_OBDCAN

#if BSP_LOG_LEVEL
static const char* TAG = "bsp_obdcan";
#endif

#define RX_QUEUE_LENGTH 4
#define COMM_TIMEOUT_MS 60

typedef struct {
    twai_node_handle_t twai_node_hdl;
    QueueHandle_t rx_queue;

    uint32_t supported_pids[2];

#if BSP_CAPS_OBDCAN_EMULATOR
    QueueHandle_t tx_queue;
    TaskHandle_t emulator_task_handle;
#endif
} bsp_obdcan_ctx_t;

static bsp_obdcan_ctx_t bsp_obdcan_ctx = { 0 };

static uint32_t reverse_bits(uint32_t x)
{
    uint32_t result = 0;
    for (int i = 0; i < 32; i++) {
        result <<= 1; // shift result left
        result |= (x & 1); // copy lowest bit of x
        x >>= 1; // shift x right
    }
    return result;
}

static bool is_pid_supported(uint8_t pid)
{
    if (pid == 0 || pid > 64)
        return false;

    uint8_t index = (pid - 1) / 32;
    uint8_t shift = (pid - 1) % 32;

    return (bsp_obdcan_ctx.supported_pids[index] >> shift) & 0x01;
}

#if BSP_LOG_LEVEL > 2
static void log_supported_pids(uint32_t value, uint8_t base_pid, uint8_t block_index)
{
    char buf[256];
    int pos = 0;

    pos += snprintf(buf + pos, sizeof(buf) - pos, "Supported PIDs[%d]: [", block_index);

    for (int i = 0; i < 32; i++) {
        if ((value >> i) & 1) {
            pos += snprintf(buf + pos, sizeof(buf) - pos, "%02X, ", base_pid + i);
        }
    }

    // Remove trailing comma and space if any
    if (pos > 2 && buf[pos - 2] == ',' && buf[pos - 1] == ' ') {
        pos -= 2;
    }

    snprintf(buf + pos, sizeof(buf) - pos, "]");
    BSP_LOGI(TAG, "%s", buf);
}
#define BSP_LOGI_SUPPORTED_PIDS(value, base_pid, block_index) log_supported_pids(value, base_pid, block_index)
#else
#define BSP_LOGI_SUPPORTED_PIDS(value, base_pid, block_index)
#endif

#if BSP_CAPS_OBDCAN_EMULATOR
#include "esp_random.h"

static void obdcan_emulator_task(void* arg)
{
    twai_frame_t tx_frame;

    uint8_t rx_buff[8];
    twai_frame_t rx_frame = { .buffer = rx_buff, .buffer_len = sizeof(rx_buff) };

    while (1) {
        if (xQueueReceive(bsp_obdcan_ctx.tx_queue, &tx_frame, portMAX_DELAY) == pdTRUE) {

            if (tx_frame.header.id != 0x7DF) {
                continue;
            }

            uint8_t mode = tx_frame.buffer[1];
            uint8_t pid = tx_frame.buffer[2];

            memset(rx_buff, 0xAA, sizeof(rx_buff));

            rx_frame.header.id = 0x7E8;
            rx_frame.header.dlc = 8;

            rx_frame.buffer[1] = 0x40 | mode;
            rx_frame.buffer[2] = pid;

            switch (pid) {
            case 0x00: {
                rx_frame.buffer[0] = 6;
                rx_frame.buffer[3] = 0x98;
                rx_frame.buffer[4] = 0x3B;
                rx_frame.buffer[5] = 0xA0;
                rx_frame.buffer[6] = 0x13;
                break;
            }
            case 0x20: {
                rx_frame.buffer[0] = 6;
                rx_frame.buffer[3] = 0xB8;
                rx_frame.buffer[4] = 0x19;
                rx_frame.buffer[5] = 0xA0;
                rx_frame.buffer[6] = 0x11;
                break;
            }
            case 0x40: {
                rx_frame.buffer[0] = 6;
                rx_frame.buffer[3] = 0xCC;
                rx_frame.buffer[4] = 0xD3;
                rx_frame.buffer[5] = 0x00;
                rx_frame.buffer[6] = 0x9D;
                break;
            }
            case 0x60: {
                rx_frame.buffer[0] = 6;
                rx_frame.buffer[3] = 0xEF;
                rx_frame.buffer[4] = 0xFF;
                rx_frame.buffer[5] = 0xFF;
                rx_frame.buffer[6] = 0xF3;
                break;
            }
            case 0x0D: // Vehicle speed
            {
                static int fake_speed = 60;
                fake_speed += (esp_random() % 3) - 1; // jitter ±1
                if (fake_speed < 0)
                    fake_speed = 0;
                if (fake_speed > 200)
                    fake_speed = 200;
                rx_frame.buffer[0] = 3;
                rx_frame.buffer[3] = fake_speed;
                break;
            }
            case 0x0C: // Engine RPM
            {
                static int base_rpm = 2500;
                int jitter = (esp_random() % 80) - 40; // ±40 RPM
                int current_rpm = (base_rpm + jitter) * 4; // OBD-II scaling
                rx_frame.buffer[0] = 4;
                rx_frame.buffer[3] = (current_rpm >> 8) & 0xFF;
                rx_frame.buffer[4] = current_rpm & 0xFF;
                break;
            }
            case 0x05: // Coolant temperature
            {
                static int base_temp = 90; // baseline in °C
                int jitter = (esp_random() % 5) - 2; // ±2 °C variation
                int current_temp = base_temp + jitter;
                // Clamp to realistic range
                if (current_temp < 70)
                    current_temp = 70;
                if (current_temp > 110)
                    current_temp = 110;
                rx_frame.buffer[0] = 3;
                rx_frame.buffer[3] = current_temp + 40; // OBD-II scaling
                break;
            }
            default:
                rx_frame.buffer[0] = 0;
                break;
            }
            // Push response into RX queue
            if (rx_frame.buffer[0]) {
                uint32_t delay_ms = (esp_random() % (COMM_TIMEOUT_MS + 5));
                vTaskDelay(pdMS_TO_TICKS(delay_ms));
                if (xQueueSend(bsp_obdcan_ctx.rx_queue, &rx_frame, 0) != pdTRUE) {
                    BSP_LOGW(TAG, "Emulator RX queue full, dropping response for PID 0x%02X", pid);
                }
            }
        }
    }
}

static esp_err_t obdcan_emulator_send_request(uint8_t mode, uint8_t pid, int timeout_ms)
{
    if (bsp_obdcan_ctx.tx_queue == NULL || bsp_obdcan_ctx.emulator_task_handle == NULL) {
        return ESP_ERR_OBDCAN_COMM;
    }

    uint8_t tx_buffer[8] = { 0x02, mode, pid, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA };
    twai_frame_t tx_frame = {
        .header = {
            .id = 0x7DF,
            .dlc = 8, // Standard Classical CAN DLC
            .ide = 0, // 11-bit ID
            .rtr = 0, // Data Frame
            .fdf = 0, // Classical CAN mode
        },
        .buffer = tx_buffer,
        .buffer_len = sizeof(tx_buffer),
    };

    // Push response into RX queue
    if (xQueueSend(bsp_obdcan_ctx.tx_queue, &tx_frame, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        BSP_LOGW(TAG, "Emulator TX queue full, dropping request for PID 0x%02X", pid);
        return ESP_ERR_OBDCAN_TIMEOUT;
    }
    return ESP_OK;
}
#else
static bool IRAM_ATTR twai_listener_rx_callback(twai_node_handle_t handle, const twai_rx_done_event_data_t* edata, void* user_ctx)
{
    uint8_t rx_buff[8];
    twai_frame_t rx_frame = {
        .buffer = rx_buff,
        .buffer_len = sizeof(rx_buff),
    };
    if (twai_node_receive_from_isr(handle, &rx_frame) == ESP_OK) {
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        xQueueSendFromISR(bsp_obdcan_ctx.rx_queue, &rx_frame, &xHigherPriorityTaskWoken);
        return (xHigherPriorityTaskWoken == pdTRUE);
    }
    return false;
}

static esp_err_t twai_send_request(uint8_t mode, uint8_t pid, int timeout_ms)
{
    if (bsp_obdcan_ctx.twai_node_hdl == NULL) {
        BSP_LOGW(TAG, "TWAI node not initialized");
        return ESP_ERR_OBDCAN_INIT;
    }
    esp_err_t err;

    uint8_t tx_buffer[8] = { 0x02, mode, pid, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA };
    twai_frame_t tx_frame = {
        .header = {
            .id = 0x7DF,
            .dlc = 8, // Standard Classical CAN DLC
            .ide = 0, // 11-bit ID
            .rtr = 0, // Data Frame
            .fdf = 0, // Classical CAN mode
        },
        .buffer = tx_buffer,
        .buffer_len = sizeof(tx_buffer),
    };

    if ((err = twai_node_transmit(bsp_obdcan_ctx.twai_node_hdl, &tx_frame, 0)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to transmit frame: %s", esp_err_to_name(err));
        return ESP_ERR_OBDCAN_COMM;
    }
    if ((err = twai_node_transmit_wait_all_done(bsp_obdcan_ctx.twai_node_hdl, timeout_ms)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to wait for transmit completion: %s", esp_err_to_name(err));
        return ESP_ERR_OBDCAN_TIMEOUT;
    }
    BSP_LOGI(TAG, "OBD-II request sent: MODE(0x%02X), PID(0x%02X)", mode, pid);
    return ESP_OK;
}
#endif

static esp_err_t bsp_obdcan_read_pid(uint8_t pid, uint32_t* value, uint32_t timeout_ms)
{
    esp_err_t err = ESP_OK;

    twai_frame_t rx_frame;
    bool got_valid = false;

    while (xQueueReceive(bsp_obdcan_ctx.rx_queue, &rx_frame, 0) == pdTRUE) {
#if BSP_LOG_LEVEL > 2
        char dump[64];
        BSP_LOGI(TAG, "Discarded RX: ID(0x%03X) DLC(%d) DATA[%s]",
            rx_frame.header.id, rx_frame.header.dlc,
            buffer_to_str(rx_frame.buffer, rx_frame.header.dlc, dump, sizeof(dump)));
#endif
    }

#if BSP_CAPS_OBDCAN_EMULATOR
    if ((err = obdcan_emulator_send_request(0x01, pid, timeout_ms)) != ESP_OK)
        return err;
#else
    if ((err = twai_send_request(0x01, pid, timeout_ms)) != ESP_OK)
        return err;
#endif

    while (xQueueReceive(bsp_obdcan_ctx.rx_queue, &rx_frame, pdMS_TO_TICKS(timeout_ms)) == pdTRUE) {
#if BSP_LOG_LEVEL > 2
        char dump[64];
        BSP_LOGI(TAG, "RX: ID(0x%03X) DLC(%d) DATA[%s]",
            rx_frame.header.id, rx_frame.header.dlc,
            buffer_to_str(rx_frame.buffer, rx_frame.header.dlc, dump, sizeof(dump)));
#endif
        if (rx_frame.header.id == 0x7E8 && rx_frame.buffer[1] == 0x41 && rx_frame.buffer[2] == pid) {
            uint8_t data_len = rx_frame.buffer[0] - 2;
            uint32_t rx_value = 0;
            for (uint8_t i = 0; i < data_len; i++) {
                rx_value = (rx_value << 8) | rx_frame.buffer[3 + i];
            }
            *value = rx_value;
            got_valid = true;
            break;
        } else {
            BSP_LOGI(TAG, "Unexpected or non-PID(0x%02X) response from ECU 0x%03X", pid, rx_frame.header.id);
        }
    }

    while (xQueueReceive(bsp_obdcan_ctx.rx_queue, &rx_frame, 0) == pdTRUE) {
#if BSP_LOG_LEVEL > 2
        char dump[64];
        BSP_LOGI(TAG, "Discarded RX: ID(0x%03X) DLC(%d) DATA[%s]",
            rx_frame.header.id, rx_frame.header.dlc,
            buffer_to_str(rx_frame.buffer, rx_frame.header.dlc, dump, sizeof(dump)));
#endif
    }

    return got_valid ? ESP_OK : ESP_ERR_OBDCAN_TIMEOUT;
}

static esp_err_t bsp_obdcan_ulp_vbat_init(void)
{
#if BSP_CAPS_VBAT_WAKEUP

    adc_unit_t unit;
    adc_channel_t channel;

    esp_err_t err;

    if ((err = bsp_adc_deinit(BSP_OBDCAN_VBAT_SEN)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to deinit VBAT GPIO%d: %s", BSP_OBDCAN_VBAT_SEN, esp_err_to_name(err));
        return err;
    }

    if (!bsp_adc_find_channel(BSP_OBDCAN_VBAT_SEN, &unit, &channel, NULL)) {
        ESP_LOGE(TAG, "VBAT GPIO%d not found in ADC map", BSP_OBDCAN_VBAT_SEN);
        return ESP_ERR_INVALID_ARG;
    }

    ulp_adc_cfg_t ulp_adc_cfg = {
        .adc_n = unit,
        .channel = channel,
        .width = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12,
        .ulp_mode = ADC_ULP_MODE_RISCV,
    };
    if ((err = ulp_adc_init(&ulp_adc_cfg)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to init ULP ADC%d.%d: %s", unit, channel, esp_err_to_name(err));
        return err;
    }

    bsp_pwr_mgt_set_adc_wakeup_source(unit, channel);

    return err;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t bsp_obdcan_init(void)
{
#if BSP_CAPS_OBDCAN_EMULATOR
    bsp_obdcan_ctx.tx_queue = xQueueCreate(4, sizeof(twai_frame_t));
    if (bsp_obdcan_ctx.tx_queue == NULL) {
        BSP_LOGE(TAG, "Failed to create TX queue");
        goto __error;
    }

    if (xTaskCreate(obdcan_emulator_task, "obdcan_emulator", 2048, NULL, 5, &bsp_obdcan_ctx.emulator_task_handle) != pdPASS) {
        BSP_LOGE(TAG, "Failed to create emulator task");
        goto __error;
    }

#else
    twai_onchip_node_config_t node_config = {
        .io_cfg = {
            .tx = BSP_OBDCAN_TXD,
            .rx = BSP_OBDCAN_RXD,
            .quanta_clk_out = -1,
            .bus_off_indicator = -1,
        },
        .bit_timing = {
            .bitrate = 500000,
        },
        // .flags = {
        //     .enable_loopback = true,
        //     .enable_self_test = true,
        // },
        .tx_queue_depth = 3,
        .fail_retry_cnt = 3,
    };

    esp_err_t err;

    if ((err = twai_new_node_onchip(&node_config, &bsp_obdcan_ctx.twai_node_hdl)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to create TWAI node: %s", esp_err_to_name(err));
        goto __error;
    }

    twai_event_callbacks_t callbacks = {
        .on_rx_done = twai_listener_rx_callback,
    };

    if ((err = twai_node_register_event_callbacks(bsp_obdcan_ctx.twai_node_hdl, &callbacks, NULL)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to register TWAI callbacks: %s", esp_err_to_name(err));
        goto __error;
    }

    twai_mask_filter_config_t filter_cfg = {
        .id = 0x7E8,
        .mask = 0x7F0,
        .is_ext = false,
        .no_classic = false,
        .no_fd = true,
        .dual_filter = false,
    };
    if ((err = twai_node_config_mask_filter(bsp_obdcan_ctx.twai_node_hdl, 0, &filter_cfg)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to set TWAI filter: %s", esp_err_to_name(err));
        goto __error;
    }

    if ((err = twai_node_enable(bsp_obdcan_ctx.twai_node_hdl)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to enable TWAI node: %s", esp_err_to_name(err));
        goto __error;
    }
#endif

    bsp_obdcan_ctx.rx_queue = xQueueCreate(RX_QUEUE_LENGTH, sizeof(twai_frame_t));
    if (bsp_obdcan_ctx.rx_queue == NULL) {
        BSP_LOGE(TAG, "Failed to create RX queue");
        goto __error;
    }

#if BSP_CAPS_VBAT_SEN
    bsp_adc_init(BSP_OBDCAN_VBAT_SEN);
#endif // BSP_CAPS_VBAT_SEN

    BSP_LOGI(TAG, "OBD-CAN initialized successfully");
    return ESP_OK;

__error:
    bsp_obdcan_deinit();
    return ESP_ERR_OBDCAN_INIT;
}

esp_err_t bsp_obdcan_deinit(void)
{
#if BSP_CAPS_OBDCAN_EMULATOR
    if (bsp_obdcan_ctx.emulator_task_handle != NULL) {
        vTaskDelete(bsp_obdcan_ctx.emulator_task_handle);
        bsp_obdcan_ctx.emulator_task_handle = NULL;
    }
    if (bsp_obdcan_ctx.tx_queue != NULL) {
        vQueueDelete(bsp_obdcan_ctx.tx_queue);
        bsp_obdcan_ctx.tx_queue = NULL;
    }
#else
    if (bsp_obdcan_ctx.twai_node_hdl != NULL) {
        esp_err_t err;

        if ((err = twai_node_disable(bsp_obdcan_ctx.twai_node_hdl)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to disable TWAI node: %s", esp_err_to_name(err));
        }

        if ((err = twai_node_delete(bsp_obdcan_ctx.twai_node_hdl)) != ESP_OK) {
            BSP_LOGE(TAG, "Failed to delete TWAI node: %s", esp_err_to_name(err));
            return ESP_ERR_OBDCAN_INIT;
        }

        bsp_obdcan_ctx.twai_node_hdl = NULL;
    }
#endif

    if (bsp_obdcan_ctx.rx_queue != NULL) {
        vQueueDelete(bsp_obdcan_ctx.rx_queue);
        bsp_obdcan_ctx.rx_queue = NULL;
    }

    BSP_LOGI(TAG, "OBD-CAN deinitialized successfully");
    return ESP_OK;
}

esp_err_t bsp_obdcan_enter_sleep_with_wakeup_source(void)
{
    esp_err_t err = ESP_OK;
#if BSP_CAPS_VBAT_WAKEUP
    if ((err = bsp_obdcan_ulp_vbat_init()) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to initialize ULP VBAT monitor: %s", esp_err_to_name(err));
    }
#endif
    return err;
}

esp_err_t bsp_obdcan_read_pids_supported(void)
{
    uint32_t raw_value;
    esp_err_t err = ESP_OK;
    uint8_t pid_query = 0x00;
    size_t index = 0;

    size_t max_entries = sizeof(bsp_obdcan_ctx.supported_pids) / sizeof(bsp_obdcan_ctx.supported_pids[0]);

    while (pid_query <= 0xE0 && index < max_entries) {
        if ((err = bsp_obdcan_read_pid(pid_query, &raw_value, COMM_TIMEOUT_MS)) != ESP_OK)
            return err;
        bsp_obdcan_ctx.supported_pids[index] = reverse_bits(raw_value);

        BSP_LOGI_SUPPORTED_PIDS(bsp_obdcan_ctx.supported_pids[index], pid_query + 1, index);

        pid_query += 0x20;
        index++;

        if (!is_pid_supported(pid_query))
            break;
    }

    return ESP_OK;
}

esp_err_t bsp_obdcan_read_battery_voltage(obdcan_data_t* vehicle_data)
{
#if BSP_CAPS_VBAT_SEN
    esp_err_t err;

#if BSP_VBAT_SEN_WITH_EMA
    static bsp_adc_ema_filter_t vbat_filter = { .initialized = false };

    if ((err = bsp_adc_read_ema(BSP_OBDCAN_VBAT_SEN, &vbat_filter, BSP_OBDCAN_VBAT_EMA_ALPHA, BSP_OBDCAN_VBAT_EMA_ALPHA_FACTOR)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to read battery voltage: %s", esp_err_to_name(err));
        return ESP_ERR_OBDCAN_VBAT;
    }
    vehicle_data->vbat_mv = BSP_OBDCAN_VBAT_SCALE(vbat_filter.value_mv);
    BSP_LOGI(TAG, "Battery voltage = %d mV (scaled %d mV)", vehicle_data->vbat_mv, vbat_filter.value_mv);
    return ESP_OK;
#else
    int value_mv;
    if ((err = bsp_adc_read(BSP_OBDCAN_VBAT_SEN, &value_mv)) != ESP_OK) {
        BSP_LOGE(TAG, "Failed to read battery voltage: %s", esp_err_to_name(err));
        return ESP_ERR_OBDCAN_VBAT;
    }
    vehicle_data->vbat_mv = BSP_OBDCAN_VBAT_SCALE(value_mv);
    BSP_LOGI(TAG, "Battery voltage = %d mV (scaled %d mV)", vehicle_data->vbat_mv, value_mv);
    return ESP_OK;
#endif
#else
    return ESP_ERR_OBDCAN_UNSUPPORTED;
#endif // BSP_CAPS_VBAT_SEN
}

esp_err_t bsp_obdcan_read_vehicle_speed(obdcan_data_t* vehicle_data)
{
    if (!is_pid_supported(0x0D))
        return ESP_ERR_OBDCAN_UNSUPPORTED;

    uint32_t raw_value;
    esp_err_t err = bsp_obdcan_read_pid(0x0D, &raw_value, COMM_TIMEOUT_MS);
    if (err != ESP_OK)
        return err;

    vehicle_data->speed = (uint8_t)(raw_value & 0xFF);
    BSP_LOGI(TAG, "Vehicle speed = %d km/h", vehicle_data->speed);
    return ESP_OK;
}

esp_err_t bsp_obdcan_read_engine_rpm(obdcan_data_t* vehicle_data)
{
    if (!is_pid_supported(0x0C))
        return ESP_ERR_OBDCAN_UNSUPPORTED;

    uint32_t raw_value;
    esp_err_t err = bsp_obdcan_read_pid(0x0C, &raw_value, COMM_TIMEOUT_MS);
    if (err != ESP_OK)
        return err;

    vehicle_data->rpm = raw_value / 4;
    BSP_LOGI(TAG, "Engine RPM = %d", vehicle_data->rpm);
    return ESP_OK;
}

esp_err_t bsp_obdcan_read_engine_coolant_temperature(obdcan_data_t* vehicle_data)
{
    if (!is_pid_supported(0x05))
        return ESP_ERR_OBDCAN_UNSUPPORTED;

    uint32_t raw_value;
    esp_err_t err = bsp_obdcan_read_pid(0x05, &raw_value, COMM_TIMEOUT_MS);
    if (err != ESP_OK)
        return err;

    vehicle_data->coolant_temp = raw_value - 40;
    BSP_LOGI(TAG, "Coolant temperature = %d degC", vehicle_data->coolant_temp);
    return ESP_OK;
}

esp_err_t bsp_obdcan_read_all(obdcan_data_t* vehicle_data)
{
    typedef esp_err_t (*pid_read_func_t)(obdcan_data_t*);

    static const struct {
        const char* label;
        uint8_t mask;
        uint8_t offset;
        pid_read_func_t read_func;
        bool is_keep_alive;
    } pids[] = {
        /* High Frequency: 100ms Interval (Alternating) */
        { "SPEED", 0x01, 0, bsp_obdcan_read_vehicle_speed, true },
        { "RPM", 0x01, 1, bsp_obdcan_read_engine_rpm, true },

        /* Low Frequency: 1.6s Interval (Staggered) */
        { "VBAT", 0x0F, 4, bsp_obdcan_read_battery_voltage, false },
        { "COOLANT", 0x0F, 12, bsp_obdcan_read_engine_coolant_temperature, true },
    };

    static uint8_t call_count = 0;
    const size_t pids_cnt = sizeof(pids) / sizeof(pids[0]);
    bool any_success = false;
    uint8_t requests_sent_in_this_cycle = 0;

    for (size_t i = 0; i < pids_cnt; i++) {
        if ((call_count & pids[i].mask) == pids[i].offset) {
            if (requests_sent_in_this_cycle > 0) {
                vTaskDelay(pdMS_TO_TICKS(5));
            }

            esp_err_t err = pids[i].read_func(vehicle_data);
            requests_sent_in_this_cycle++;

            if (err == ESP_OK && pids[i].is_keep_alive) {
                any_success = true;
            }
        }
    }

    call_count++;

    return any_success ? ESP_OK : ESP_FAIL;
}

#endif // BSP_CAPS_OBDCAN
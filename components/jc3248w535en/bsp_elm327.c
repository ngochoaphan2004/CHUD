#include "bsp/jc3248w535en.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/uart.h"

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 3
#endif

#include "bsp/log.h"

#if BSP_CAPS_ELM327

#error "Deprecated. Do not use"

#define BSP_ELM327_RX_BUF_SIZE (1024)
#define BSP_ELM327_RX_TIMEOUT_MS (100)

// #define BSP_ELM327_RESPONSE_EMULATOR

static const char* TAG = "bsp_elm327";

char* bsp_elm327_rx_buf = NULL;

typedef struct {
    // From PID 0x00 (Mask 0)
    uint8_t coolant_temp_05 : 1;
    uint8_t engine_rpm_0c : 1;
    uint8_t speed_0d : 1;
    // From PID 0x40 (Mask 2)
    uint8_t fuel_type_51 : 1;
} vehicle_supported_pid_t;

vehicle_supported_pid_t vehicle_supported_pids = { 0 };

#define IS_PID_SUPPORTED(mask, pid) (((mask) >> (32 - (pid))) & 0x01)

/**
 * @brief Send a command to the ELM327 and read its response.
 *
 * This function writes an OBD-II or AT command to the ELM327 via UART, then reads back the response into bsp_elm327_rx_buf. It handles prompt
 * detection ('>'), trims trailing CR/LF, and validates the response against an expected substring if provided.
 *
 * @param cmd           Command string to send (e.g., "010D\r"). If NULL, no TX is performed.
 * @param expected_resp Substring expected in the response (e.g., "410D"). If NULL, any response is accepted.
 * @param timeout_ms    Maximum time to wait for a response in milliseconds.
 *
 * @return Number of bytes read on success,
 *         ELM327_ERR_COMM     on communication error,
 *         ELM327_ERR_TIMEOUT  if no response within timeout,
 *         ELM327_ERR_PARSE    if response does not contain expected substring.
 */
int bsp_elm327_send_cmd(const char* cmd, const char* expected_resp, int timeout_ms)
{
#if defined(BSP_ELM327_RESPONSE_EMULATOR)
    // Fake responses for testing
    static char previous_cmd[128] = { 0 };

    if (cmd != NULL) {
        BSP_BUFFER_HEXDUMP("bsp_elm327: TX>>", cmd, strlen(cmd));

        strncpy(previous_cmd, cmd, sizeof(previous_cmd) - 1);
        if (strcmp(cmd, "ATZ\r") == 0) {
            strcpy(bsp_elm327_rx_buf, "ELM327 v1.5-EMU\r>");
        } else if (strcmp(cmd, "ATRV\r") == 0) {
            float fake_volt = 13.5f + ((rand() % 10) / 10.0f);
            sprintf(bsp_elm327_rx_buf, "%.1fV\r>", fake_volt);
            // sprintf(bsp_elm327_rx_buf, "?>");
        } else if (strncmp(cmd, "AT", 2) == 0) {
            strcpy(bsp_elm327_rx_buf, "OK\r>");
        } else if (strcmp(cmd, "0100\r") == 0) {
            // strcpy(bsp_elm327_rx_buf, "SEARCHING...\r");
            strcpy(bsp_elm327_rx_buf, "SEARCHING...\r4100983BA013\r410098188013\r>");
        } else if (strcmp(cmd, "0120\r") == 0) {
            strcpy(bsp_elm327_rx_buf, "4120B819A011\r412080018001\r>");
        } else if (strcmp(cmd, "0140\r") == 0) {
            strcpy(bsp_elm327_rx_buf, "4140CCD3009D\r4140C0000000\r>");
        } else if (strcmp(cmd, "0160\r") == 0) {
            strcpy(bsp_elm327_rx_buf, "4160EFFFFFF3\r>");
        } else if (strcmp(cmd, "0151\r") == 0) {
            strcpy(bsp_elm327_rx_buf, "415104\r>");
        } else if (strcmp(cmd, "010D\r") == 0) {
            static int fake_speed = 60;
            fake_speed += (rand() % 3) - 1; // Change by -1, 0, or 1
            if (fake_speed < 0)
                fake_speed = 0;
            if (fake_speed > 200)
                fake_speed = 200;
            sprintf(bsp_elm327_rx_buf, "410D%02X\r>", fake_speed);
        } else if (strcmp(cmd, "010C\r") == 0) {
            static int base_rpm = 2500;
            int jitter = (rand() % 80) - 40;
            int current_rpm = (base_rpm + jitter) * 4; // Multiply by 4 because the formula divides by 4
            sprintf(bsp_elm327_rx_buf, "410C%04X\r>", (uint16_t)current_rpm);
        } else if (strcmp(cmd, "0105\r") == 0) {
            // Simulate a warm engine at 92°C
            // (92 + 40) = 132 -> Hex 0x84
            strcpy(bsp_elm327_rx_buf, "410584\r>");
        } else {
            return -ELM327_ERR_UNSUPPORTED;
        }
    } else {
        if (strcmp(previous_cmd, "0100\r") == 0) {
            vTaskDelay(pdMS_TO_TICKS(5000));
            // strcpy(bsp_elm327_rx_buf, "UNABLE TO CONNECT\r>");
            strcpy(bsp_elm327_rx_buf, "4100BE3FA813\r>");
        } else {
            return -ELM327_ERR_UNSUPPORTED;
        }
    }

    int total_read = strlen(bsp_elm327_rx_buf);

    // Strip prompt
    char* prompt = strchr(bsp_elm327_rx_buf, '>');
    if (prompt) {
        *prompt = '\0';
        total_read = strlen(bsp_elm327_rx_buf);
    }
    // Trim trailing CR/LF
    while (total_read > 0 && (bsp_elm327_rx_buf[total_read - 1] == '\r' || bsp_elm327_rx_buf[total_read - 1] == '\n')) {
        bsp_elm327_rx_buf[--total_read] = '\0';
    }

    BSP_BUFFER_HEXDUMP("bsp_elm327: RX<<", bsp_elm327_rx_buf, total_read);

    if (expected_resp) {
        if (strcasestr(bsp_elm327_rx_buf, expected_resp) != NULL)
            return total_read;
        else
            return -ELM327_ERR_PARSE;
    }
    return total_read;
#else
    if (bsp_elm327_rx_buf == NULL)
        return -ELM327_ERR_COMM;

    uart_flush_input(BSP_ELM327_UART_PORT_NUM);
    bsp_elm327_rx_buf[0] = '\0';

    if (cmd != NULL) {
        BSP_BUFFER_HEXDUMP("bsp_elm327: TX>>", cmd, strlen(cmd));

        if (uart_write_bytes(BSP_ELM327_UART_PORT_NUM, cmd, strlen(cmd)) <= 0)
            return -ELM327_ERR_COMM;
    }

    int total_read = 0;
    TickType_t start_tick = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start_tick) < pdMS_TO_TICKS(timeout_ms)) {
        int bytes = uart_read_bytes(BSP_ELM327_UART_PORT_NUM, bsp_elm327_rx_buf + total_read, BSP_ELM327_RX_BUF_SIZE - 1 - total_read, pdMS_TO_TICKS(50));
        if (bytes < 0)
            return -ELM327_ERR_COMM;
        if (bytes == 0)
            continue;
        total_read += bytes;
        bsp_elm327_rx_buf[total_read] = '\0';
        if (strchr(bsp_elm327_rx_buf, '>'))
            break;
    }
    if (total_read == 0)
        return -ELM327_ERR_TIMEOUT;

    // Strip prompt
    char* prompt = strchr(bsp_elm327_rx_buf, '>');
    if (prompt) {
        *prompt = '\0';
        total_read = strlen(bsp_elm327_rx_buf);
    }
    // Trim trailing CR/LF
    while (total_read > 0 && (bsp_elm327_rx_buf[total_read - 1] == '\r' || bsp_elm327_rx_buf[total_read - 1] == '\n')) {
        bsp_elm327_rx_buf[--total_read] = '\0';
    }

    BSP_BUFFER_HEXDUMP("bsp_elm327: RX<<", bsp_elm327_rx_buf, total_read);

    if (expected_resp)
        return (strcasestr(bsp_elm327_rx_buf, expected_resp) != NULL) ? total_read : -ELM327_ERR_PARSE;

    return total_read;

    /*
    int bytes_read = uart_read_bytes(BSP_ELM327_UART_PORT_NUM, bsp_elm327_rx_buf, (BSP_ELM327_RX_BUF_SIZE - 1), pdMS_TO_TICKS(timeout_ms));
    if (bytes_read == 0)
        return -ELM327_ERR_TIMEOUT;
    else if (bytes_read < 0)
        return -ELM327_ERR_COMM;

    bsp_elm327_rx_buf[bytes_read] = '\0';

    // Remove prompt
    char* prompt = strchr(bsp_elm327_rx_buf, '>');
    if (prompt)
        *prompt = '\0';

    // Trim trailing \r or \n
    int len = strlen(bsp_elm327_rx_buf);
    while (len > 0 && (bsp_elm327_rx_buf[len - 1] == '\r' || bsp_elm327_rx_buf[len - 1] == '\n')) {
        bsp_elm327_rx_buf[--len] = '\0';
    }

    bytes_read = strlen(bsp_elm327_rx_buf);

    BSP_BUFFER_HEXDUMP("bsp_elm327: RX<<", bsp_elm327_rx_buf, bytes_read);

    if (expected_resp) {
        if (strcasestr(bsp_elm327_rx_buf, expected_resp) != NULL)
            return bytes_read;
        else
            return -ELM327_ERR_PARSE;
    }
    return bytes_read;
    */
#endif // BSP_ELM327_RESPONSE_EMULATOR
}

elm327_err_t bsp_elm327_init(void)
{
    if (bsp_elm327_rx_buf != NULL)
        return ELM327_OK;

    uart_config_t uart_config = {
        .baud_rate = BSP_ELM327_UART_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    if (uart_driver_install(BSP_ELM327_UART_PORT_NUM, BSP_ELM327_RX_BUF_SIZE * 2, 0, 0, NULL, 0) != ESP_OK) {
        BSP_LOGE(TAG, "UART driver install failed");
        return ELM327_ERR_INIT;
    }

    if (uart_param_config(BSP_ELM327_UART_PORT_NUM, &uart_config) != ESP_OK) {
        BSP_LOGE(TAG, "UART param config failed");
        goto __err_driver_delete;
    }

    if (uart_set_pin(BSP_ELM327_UART_PORT_NUM, BSP_ELM327_UART_TXD, BSP_ELM327_UART_RXD, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
        BSP_LOGE(TAG, "UART set pin failed");
        goto __err_driver_delete;
    }

    bsp_elm327_rx_buf = calloc(1, BSP_ELM327_RX_BUF_SIZE);
    if (bsp_elm327_rx_buf == NULL) {
        BSP_LOGE(TAG, "RX buffer allocation failed");
        goto __err_driver_delete;
    }

    // Hardware check
    if (bsp_elm327_send_cmd("ATZ\r", "ELM327", 2000) <= 0) {
        ELM327_ERR_LOGW(TAG, "ELM327 not responding", ELM327_ERR_INIT);
        goto __err_free_buf;
    }
    // Disable echo
    if (bsp_elm327_send_cmd("ATE0\r", "OK", BSP_ELM327_RX_TIMEOUT_MS) <= 0) {
        ELM327_ERR_LOGW(TAG, "ELM327 Echo Off (ATE0) failed", ELM327_ERR_INIT);
        goto __err_free_buf;
    }
    // Disable linefeeds
    if (bsp_elm327_send_cmd("ATL0\r", "OK", BSP_ELM327_RX_TIMEOUT_MS) <= 0) {
        ELM327_ERR_LOGW(TAG, "ELM327 Linefeeds Off (ATL0) failed", ELM327_ERR_INIT);
        goto __err_free_buf;
    }
    // Disable spaces
    if (bsp_elm327_send_cmd("ATS0\r", "OK", BSP_ELM327_RX_TIMEOUT_MS) <= 0) {
        ELM327_ERR_LOGW(TAG, "ELM327 Spaces Off (ATS0) failed", ELM327_ERR_INIT);
        goto __err_free_buf;
    }
    // Disable headers
    if (bsp_elm327_send_cmd("ATH0\r", "OK", BSP_ELM327_RX_TIMEOUT_MS) <= 0) {
        ELM327_ERR_LOGW(TAG, "ELM327 Headers Off (ATH0) failed", ELM327_ERR_INIT);
        goto __err_free_buf;
    }
    // Auto protocol
    if (bsp_elm327_send_cmd("ATSP0\r", "OK", BSP_ELM327_RX_TIMEOUT_MS) <= 0) {
        ELM327_ERR_LOGW(TAG, "ELM327 Auto Protocol (ATSP0) failed", ELM327_ERR_INIT);
        goto __err_free_buf;
    }

    return ELM327_OK;

__err_free_buf:
    if (bsp_elm327_rx_buf) {
        free(bsp_elm327_rx_buf);
        bsp_elm327_rx_buf = NULL;
    }

__err_driver_delete:
    uart_driver_delete(BSP_ELM327_UART_PORT_NUM);

    return ELM327_ERR_INIT;
}

elm327_err_t bsp_elm327_deinit(void)
{
    if (bsp_elm327_rx_buf) {
        free(bsp_elm327_rx_buf);
        bsp_elm327_rx_buf = NULL;
    }
    if (uart_is_driver_installed(BSP_ELM327_UART_PORT_NUM)) {
        uart_driver_delete(BSP_ELM327_UART_PORT_NUM);
    }
    return ELM327_OK;
}

inline elm327_err_t bsp_elm327_initialized(void)
{
    return bsp_elm327_rx_buf == NULL ? ELM327_ERR_INIT : ELM327_OK;
}

/**
 * @brief Check if a vehicle is connected and discover supported PIDs.
 *
 * This function performs a multi-step process to verify that the vehicle is connected via the ELM327 interface and determines which OBD-II PIDs
 * are supported by the ECU.
 *
 * Steps:
 *   1. Pre-check voltage to ensure ignition is ON and ECU is powered.
 *   2. Send initial PID request (0100) to check for supported PIDs.
 *   3. Handle "SEARCHING..." state from ELM327 by retrying until ECU responds.
 *   4. Parse PID support bitmasks and iterate through subsequent blocks (0120, 0140, 0160) to discover additional supported PIDs.
 *
 * @param vehicle_data Pointer to elm327_data_t structure for storing results.
 *
 * @return ELM327_OK               if connection established and PIDs discovered,
 *         ELM327_ERR_INIT         if initialization failed,
 *         ELM327_ERR_VOLTAGE      if voltage too low,
 *         ELM327_ERR_UN_CONNECT   if unable to connect,
 *         ELM327_ERR_COMM         on communication error,
 *         ELM327_ERR_TIMEOUT      if no response within timeout.
 */
elm327_err_t bsp_elm327_vehicle_connected(elm327_data_t* vehicle_data)
{
    if (bsp_elm327_read_voltage(vehicle_data) != ELM327_OK)
        return ELM327_ERR_INIT;

    if (vehicle_data->voltage_x10 < 126)
        return ELM327_ERR_VOLTAGE;

    int result = bsp_elm327_send_cmd("0100\r", NULL, BSP_ELM327_RX_TIMEOUT_MS);
    if (result < 0)
        return ELM327_ERR_UN_CONNECT;

    char* resp = strstr(bsp_elm327_rx_buf, "4100");

    if (resp == NULL) {
        if (strcasestr(bsp_elm327_rx_buf, "SEARCHING") != NULL) {
            result = bsp_elm327_send_cmd(NULL, NULL, 10000);
            if (result < 0)
                return (elm327_err_t)(-result);
            resp = strstr(bsp_elm327_rx_buf, "4100");
        }
        if (resp == NULL) {
            if (strcasestr(bsp_elm327_rx_buf, "ELM327") != NULL)
                return ELM327_ERR_INIT;
            return ELM327_ERR_UN_CONNECT;
        }
    }

    {
        uint8_t current_block = 0x00;
        bool has_more = false;
        uint32_t pid_mask = 0UL;

        if (sscanf(resp + 4, "%8lX", &pid_mask) == 1) {
            vehicle_supported_pids.coolant_temp_05 = IS_PID_SUPPORTED(pid_mask, 0x05);
            vehicle_supported_pids.engine_rpm_0c = IS_PID_SUPPORTED(pid_mask, 0x0C);
            vehicle_supported_pids.speed_0d = IS_PID_SUPPORTED(pid_mask, 0x0D);

            has_more = (pid_mask & 0x00000001); // Bit 0 indicates "Next Block Available"
            current_block = 0x20;
        }

        while (has_more && current_block <= 0x60) {
            char cmd[8], header[8];
            sprintf(cmd, "01%02X\r", current_block);
            sprintf(header, "41%02X", current_block);

            if (bsp_elm327_send_cmd(cmd, header, BSP_ELM327_RX_TIMEOUT_MS) < 0)
                break;

            resp = strstr(bsp_elm327_rx_buf, header);
            if (resp && sscanf(resp + 4, "%8lX", &pid_mask) == 1) {
                if (current_block == 0x40) {
                    // PID 0x51 is the 17th bit in the 0x41-0x60 range (0x51 - 0x40 = 0x11 = 17)
                    vehicle_supported_pids.fuel_type_51 = IS_PID_SUPPORTED(pid_mask, 17);
                }
                has_more = (pid_mask & 0x00000001);
                current_block += 0x20;
            } else {
                has_more = false;
            }
        }

        BSP_LOGI(TAG, "Supported PIDs: coolant_temp=%d, rpm=%d, speed=%d, fuel_type=%d",
            vehicle_supported_pids.coolant_temp_05,
            vehicle_supported_pids.engine_rpm_0c,
            vehicle_supported_pids.speed_0d,
            vehicle_supported_pids.fuel_type_51);
    }
    return ELM327_OK;
}

/**
 * @brief Read vehicle battery voltage via ELM327.
 *
 * This function sends the "ATRV" command to the ELM327 adapter, which returns the current vehicle voltage as a string (e.g., "13.5V").
 * The response is parsed into a floating-point value and stored in vehicle_data->voltage_x10 (scaled by 100 for integer representation).
 *
 * @param vehicle_data Pointer to elm327_data_t structure for storing voltage.
 *
 * @return ELM327_OK           if voltage successfully read and parsed,
 *         ELM327_ERR_PARSE    if response could not be parsed,
 *         ELM327_ERR_COMM     on communication error,
 *         ELM327_ERR_TIMEOUT  if no response within timeout.
 */
elm327_err_t bsp_elm327_read_voltage(elm327_data_t* vehicle_data)
{
    float voltage;
    int result = bsp_elm327_send_cmd("ATRV\r", NULL, BSP_ELM327_RX_TIMEOUT_MS);
    if (result > 0) {
        if (sscanf(bsp_elm327_rx_buf, "%fV", &voltage) == 1) {
            vehicle_data->voltage_x10 = (uint8_t)(voltage * 10.0f);
            return ELM327_OK;
        }
        BSP_LOGW(TAG, "Failed to parse voltage response: %s", bsp_elm327_rx_buf);
        return ELM327_ERR_PARSE;
    }

    BSP_LOGW(TAG, "Voltage read failed, result=%d", result);
    vehicle_data->voltage_x10 = 0;
    return (elm327_err_t)(-result);
}

/**
 * @brief Read vehicle speed via ELM327.
 *
 * Sends the OBD-II command "010D" (Service 01, PID 0D) to request the current vehicle speed. The ELM327 responds with a string of the form
 * "410DXX", where XX is a single byte in hexadecimal representing the speed in km/h (0–255).
 *
 * Example:
 *   Command:  "010D\r"
 *   Response: "410D3C" → 0x3C = 60 km/h
 *
 * @param vehicle_data Pointer to elm327_data_t structure for storing speed.
 *
 * @return ELM327_OK               if speed successfully read and parsed,
 *         ELM327_ERR_UNSUPPORTED if PID 0x0D is not supported by ECU,
 *         ELM327_ERR_PARSE        if response could not be parsed,
 *         ELM327_ERR_COMM         if no valid response received,
 *         ELM327_ERR_NO_DATA      if no response within timeout or returned "NO DATA"
 */
elm327_err_t bsp_elm327_read_vehicle_speed(elm327_data_t* vehicle_data)
{
    if (vehicle_supported_pids.speed_0d == 0) {
        BSP_LOGW(TAG, "Vehicle speed PID 0x0D not supported by ECU");
        return ELM327_ERR_UNSUPPORTED;
    }

    int result = bsp_elm327_send_cmd("010D\r", "410D", BSP_ELM327_RX_TIMEOUT_MS);
    if (result > 0) {
        unsigned int raw_val = 0;
        if (sscanf(bsp_elm327_rx_buf + 4, "%02X", &raw_val) == 1) {
            // raw_val = (raw_val * 108) / 100 + 2;
            vehicle_data->speed = (uint8_t)raw_val;
            return ELM327_OK;
        } else {
            BSP_LOGW(TAG, "Failed to parse vehicle speed response: %s", bsp_elm327_rx_buf);
            vehicle_data->speed = 0;
            return ELM327_ERR_PARSE;
        }
    } else {
        BSP_LOGW(TAG, "Vehicle speed read failed, result=%d", result);
        vehicle_data->speed = 0;
        return (elm327_err_t)(-result);
    }
}

/**
 * @brief Read engine RPM via ELM327.
 *
 * Sends the OBD-II command "010C" (Service 01, PID 0C) to request the current engine RPM. The ELM327 responds with a string of the form
 * "410CXXXX", where XXXX is a two-byte hexadecimal value.
 *
 * Formula:
 *   RPM = ((A * 256) + B) / 4
 *   - A = high byte
 *   - B = low byte
 *
 * Example:
 *   Command:  "010C\r"
 *   Response: "410C1AF8"
 *   Parse:    0x1A = 26, 0xF8 = 248
 *             RPM = ((26 * 256) + 248) / 4 = 1726 RPM
 *
 * @param vehicle_data Pointer to elm327_data_t structure for storing RPM.
 *
 * @return ELM327_OK               if RPM successfully read and parsed,
 *         ELM327_ERR_UNSUPPORTED  if PID 0x0D is not supported by ECU,
 *         ELM327_ERR_PARSE        if response could not be parsed,
 *         ELM327_ERR_COMM         if communication error occurred,
 *         ELM327_ERR_TIMEOUT      if no response within timeout.
 */
elm327_err_t bsp_elm327_read_engine_rpm(elm327_data_t* vehicle_data)
{
    if (vehicle_supported_pids.engine_rpm_0c == 0) {
        BSP_LOGW(TAG, "Engine RPM PID 0x0C not supported by ECU");
        return ELM327_ERR_UNSUPPORTED;
    }

    int result = bsp_elm327_send_cmd("010C\r", "410C", BSP_ELM327_RX_TIMEOUT_MS);
    if (result > 0) {
        unsigned int raw_val = 0;
        if (sscanf(bsp_elm327_rx_buf + 4, "%04X", &raw_val) == 1) {
            vehicle_data->rpm = (uint16_t)(raw_val / 4);
            return ELM327_OK;
        } else {
            BSP_LOGW(TAG, "Failed to parse RPM response: %s", bsp_elm327_rx_buf);
            vehicle_data->rpm = 0;
            return ELM327_ERR_PARSE;
        }
    }
    BSP_LOGW(TAG, "Engine RPM read failed, result=%d", result);
    vehicle_data->rpm = 0;
    return (elm327_err_t)(-result);
}

/**
 * @brief Read engine coolant temperature via ELM327.
 *
 * Sends the OBD-II command "0105" (Service 01, PID 05) to request the current engine coolant temperature.
 * The ELM327 responds with a string of the form "4105XX", where XX is a single byte in hexadecimal.
 *
 * Formula:
 *   Coolant Temperature (°C) = A - 40
 *   - A = raw byte value (0–255)
 *   - Resulting range: -40 to +215 °C
 *
 * Example:
 *   Command:  "0105\r"
 *   Response: "41057B"
 *   Parse:    0x7B = 123
 *             Coolant Temp = 123 - 40 = 83 °C
 *
 * Failure responses:
 *   "NO DATA"   → Ignition may be OFF or PID not supported
 *   "CAN ERROR" → Check physical connection/protocol
 *   "?"         → Syntax error sent to ELM327
 *
 * @param vehicle_data Pointer to elm327_data_t structure for storing coolant temperature.
 *
 * @return ELM327_OK               if coolant temperature successfully read and parsed,
 *         ELM327_ERR_UNSUPPORTED  if PID 0x05 is not supported by ECU,
 *         ELM327_ERR_PARSE        if response could not be parsed,
 *         ELM327_ERR_COMM         if communication error occurred,
 *         ELM327_ERR_NO_DATA      if ECU returned "NO DATA".
 */
elm327_err_t bsp_elm327_read_engine_coolant_temperature(elm327_data_t* vehicle_data)
{
    if (vehicle_supported_pids.coolant_temp_05 == 0) {
        BSP_LOGW(TAG, "Coolant temperature PID 0x05 not supported by ECU");
        return ELM327_ERR_UNSUPPORTED;
    }

    int result = bsp_elm327_send_cmd("0105\r", "4105", BSP_ELM327_RX_TIMEOUT_MS);
    if (result > 0) {
        unsigned int raw_val = 0;
        if (sscanf(bsp_elm327_rx_buf + 4, "%02X", &raw_val) == 1) {
            vehicle_data->coolant_temp = (int16_t)raw_val - 40;
            return ELM327_OK;
        } else {
            ESP_LOGW(TAG, "Failed to parse coolant temperature response: %s", bsp_elm327_rx_buf);
            vehicle_data->coolant_temp = 0;
            return ELM327_ERR_PARSE;
        }
    } else {
        BSP_LOGW(TAG, "Coolant temperature read failed, result=%d", result);
        vehicle_data->coolant_temp = 0;
        return ELM327_ERR_COMM;
    }
}

elm327_err_t bsp_elm327_read_all(elm327_data_t* vehicle_data)
{
    elm327_err_t status = ELM327_OK;

    if (bsp_elm327_read_voltage(vehicle_data) != ELM327_OK)
        status |= ELM327_ERR_VOLTAGE;

    if (bsp_elm327_read_vehicle_speed(vehicle_data) != ELM327_OK)
        status |= ELM327_ERR_SPEED;

    if (bsp_elm327_read_engine_rpm(vehicle_data) != ELM327_OK)
        status |= ELM327_ERR_RPM;

    if (bsp_elm327_read_engine_coolant_temperature(vehicle_data) != ELM327_OK)
        status |= ELM327_ERR_COOLANT;

    return status;
}

#endif // BSP_CAPS_ELM327
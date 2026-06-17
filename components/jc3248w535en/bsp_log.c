#include "bsp/jc3248w535en.h"

#include "bsp/log.h"

typedef struct {
    esp_err_t flag;
    const char* abbrev;
} obdcan_err_map_t;

const char* obdcan_err_to_name(esp_err_t err)
{
    if (err & ESP_ERR_OBDCAN_BASE) {
        err &= ESP_ERR_OBDCAN_MASK;

        static __thread char buf[64];
        buf[0] = '\0';
        strcat(buf, "[");

        static const obdcan_err_map_t map[] = {
            { ESP_ERR_OBDCAN_INIT, "INIT" },
            { ESP_ERR_OBDCAN_COMM, "COMM" },
            { ESP_ERR_OBDCAN_TIMEOUT, "TIME" },
            { ESP_ERR_OBDCAN_UNSUPPORTED, "UNSP" },
            { ESP_ERR_OBDCAN_VBAT, "VBAT" },
            { ESP_ERR_OBDCAN_SPEED, "SPD" },
            { ESP_ERR_OBDCAN_RPM, "RPM" },
            { ESP_ERR_OBDCAN_COOLANT, "CTMP" },
        };
        for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
            if (err & map[i].flag) {
                strcat(buf, map[i].abbrev);
                strcat(buf, " ");
            }
        }
        // Trim trailing space
        size_t len = strlen(buf);
        if (len > 0 && buf[len - 1] == ' ') {
            buf[len - 1] = '\0';
        }

        strcat(buf, "]");

        return buf;
    } else {
        return esp_err_to_name(err);
    }
}

const char* buffer_to_str(const void* buffer, size_t len, char* out, size_t out_size)
{
    const unsigned char* buf = (const unsigned char*)buffer;
    size_t pos = 0;

    for (size_t i = 0; i < len && pos < out_size; i++) {
        int written = snprintf(out + pos, out_size - pos, "%02X ", buf[i]);
        if (written < 0 || (size_t)written >= out_size - pos) {
            break; // stop if buffer full
        }
        pos += written;
    }

    // Trim trailing space
    if (pos > 0 && out[pos - 1] == ' ') {
        out[pos - 1] = '\0';
    } else {
        out[pos] = '\0';
    }

    return out;
}

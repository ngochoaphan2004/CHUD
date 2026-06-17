#pragma once

#include "esp_log.h"

#ifdef __cplusplus
extern "C" {
#endif

// BSP_LOG_LEVEL values:
// 0 = no logs
// 1 = error only
// 2 = warning + error
// 3 = info + warning + error

#ifndef BSP_LOG_LEVEL
#define BSP_LOG_LEVEL 0
#endif

#if BSP_LOG_LEVEL >= 1
#define BSP_LOGE(tag, msg, ...) ESP_LOGE(tag, msg, ##__VA_ARGS__)
#else
#define BSP_LOGE(tag, msg, ...)
#endif

#if BSP_LOG_LEVEL >= 2
#define BSP_LOGW(tag, msg, ...) ESP_LOGW(tag, msg, ##__VA_ARGS__)
#else
#define BSP_LOGW(tag, msg, ...)
#endif

#if BSP_LOG_LEVEL >= 3
#define BSP_LOGI(tag, msg, ...)           ESP_LOGI(tag, msg, ##__VA_ARGS__)
#define BSP_BUFFER_HEXDUMP(tag, buf, len) ESP_LOG_BUFFER_HEXDUMP(tag, buf, len, ESP_LOG_INFO)
#else
#define BSP_LOGI(tag, msg, ...)
#define BSP_BUFFER_HEXDUMP(tag, buf, len)
#endif

#if BSP_LOG_LEVEL >= 4
#define BSP_LOGD(tag, msg, ...) ESP_LOGD(tag, msg, ##__VA_ARGS__)
#else
#define BSP_LOGD(tag, msg, ...)
#endif

const char* obdcan_err_to_name(esp_err_t err);
const char* buffer_to_str(const void* buffer, size_t len, char* out, size_t out_size);

#ifdef __cplusplus
}
#endif

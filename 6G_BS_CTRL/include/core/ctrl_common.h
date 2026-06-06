#ifndef CTRL_COMMON_H
#define CTRL_COMMON_H

#include <stdint.h>
#include <stdbool.h>

/* ============ 通用返回码 ============ */
typedef enum {
    CTRL_OK       = 0,
    CTRL_ERROR    = -1,
    CTRL_TIMEOUT  = -2,
    CTRL_BUSY     = -3,
    CTRL_INVALID_PARAM = -4,
    CTRL_NOT_INITIALIZED = -5,
    CTRL_HARDWARE_FAULT  = -6,
    CTRL_NOT_SUPPORTED   = -7,
    CTRL_AUTH_FAILED     = -8
} ctrl_status_t;

/* ============ 日志级别 ============ */
typedef enum {
    CLOG_DEBUG,
    CLOG_INFO,
    CLOG_WARN,
    CLOG_ERROR,
    CLOG_FATAL
} ctrl_log_level_t;

typedef void (*ctrl_log_callback_t)(ctrl_log_level_t level, const char *module, const char *msg);

#endif

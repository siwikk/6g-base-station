#ifndef BS_REMOTE_H
#define BS_REMOTE_H

#include "core/ctrl_common.h"

/* ============ 远程指令类型 ============ */
typedef enum {
    REMOTE_CMD_POWER_ON,
    REMOTE_CMD_POWER_OFF,
    REMOTE_CMD_RESTART,
    REMOTE_CMD_RESET,
    REMOTE_CMD_APPLY_CONFIG,
    REMOTE_CMD_OTA_UPDATE,
    REMOTE_CMD_GET_STATUS,
    REMOTE_CMD_GET_CONFIG,
    REMOTE_CMD_SELF_TEST,
    REMOTE_CMD_CLEAR_ALARM,
    REMOTE_CMD_COUNT
} remote_cmd_t;

extern const char* remote_cmd_name(remote_cmd_t cmd);

/* ============ 指令结果 ============ */
typedef struct {
    remote_cmd_t  cmd;
    ctrl_status_t result;
    char          message[128];
    uint32_t      timestamp;
} cmd_result_t;

/* ============ 指令回调 ============ */
typedef ctrl_status_t (*remote_cmd_handler_t)(remote_cmd_t cmd, const char *params, cmd_result_t *result);

/* ============ API ============ */
ctrl_status_t remote_init(void);
ctrl_status_t remote_deinit(void);

/**
 * @brief 注册指令处理函数
 */
ctrl_status_t remote_register_handler(remote_cmd_handler_t handler);

/**
 * @brief 执行远程指令（可从网络/MQTT接口调用）
 * @param cmd    指令类型
 * @param params 指令参数（JSON字符串，可NULL）
 * @param result 输出结果
 */
ctrl_status_t remote_execute(remote_cmd_t cmd, const char *params, cmd_result_t *result);

/**
 * @brief 获取指令名称
 */
const char* remote_cmd_to_string(remote_cmd_t cmd);

#endif

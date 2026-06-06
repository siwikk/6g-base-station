#include "core/bs_remote.h"
#include <stdio.h>
#include <string.h>

/* ============ 指令名称表 ============ */
static const char *cmd_names[REMOTE_CMD_COUNT] = {
    "POWER_ON", "POWER_OFF", "RESTART", "RESET",
    "APPLY_CONFIG", "OTA_UPDATE", "GET_STATUS",
    "GET_CONFIG", "SELF_TEST", "CLEAR_ALARM"
};

const char* remote_cmd_name(remote_cmd_t cmd)
{
    if (cmd >= REMOTE_CMD_COUNT) return "UNKNOWN";
    return cmd_names[cmd];
}

/* ============ 内部变量 ============ */
static remote_cmd_handler_t cmd_handler = NULL;
static bool remote_initialized = false;

/* ============ 初始化 ============ */
ctrl_status_t remote_init(void)
{
    remote_initialized = true;
    printf("[REMOTE] 远程指令模块初始化完成\n");
    return CTRL_OK;
}

ctrl_status_t remote_deinit(void)
{
    remote_initialized = false;
    cmd_handler = NULL;
    return CTRL_OK;
}

/* ============ 注册指令处理函数 ============ */
ctrl_status_t remote_register_handler(remote_cmd_handler_t handler)
{
    if (!handler) return CTRL_INVALID_PARAM;
    cmd_handler = handler;
    return CTRL_OK;
}

/* ============ 执行远程指令 ============ */
ctrl_status_t remote_execute(remote_cmd_t cmd, const char *params, cmd_result_t *result)
{
    if (!remote_initialized) return CTRL_NOT_INITIALIZED;
    if (!result) return CTRL_INVALID_PARAM;
    if (cmd >= REMOTE_CMD_COUNT) return CTRL_INVALID_PARAM;

    memset(result, 0, sizeof(cmd_result_t));
    result->cmd = cmd;
    result->timestamp = 0; /* TODO: 获取系统时间 */

    printf("[REMOTE] 执行指令: %s", remote_cmd_to_string(cmd));
    if (params) printf(" (参数: %s)", params);
    printf("\n");

    /* 内置指令处理 */
    switch (cmd) {
    case REMOTE_CMD_POWER_ON:
        /* 触发状态机事件 */
        // fsm_send_event(EVENT_POWER_ON);
        snprintf(result->message, sizeof(result->message), "基站开机指令已下发");
        break;

    case REMOTE_CMD_POWER_OFF:
        // fsm_send_event(EVENT_REMOTE_SHUTDOWN);
        snprintf(result->message, sizeof(result->message), "基站关机指令已下发");
        break;

    case REMOTE_CMD_RESTART:
        // fsm_send_event(EVENT_REMOTE_SHUTDOWN);
        // delay_ms(2000);
        // fsm_send_event(EVENT_POWER_ON);
        snprintf(result->message, sizeof(result->message), "基站重启指令已下发");
        break;

    case REMOTE_CMD_RESET:
        snprintf(result->message, sizeof(result->message), "基站复位指令已下发");
        break;

    case REMOTE_CMD_APPLY_CONFIG:
        snprintf(result->message, sizeof(result->message), "配置已应用");
        break;

    case REMOTE_CMD_GET_STATUS:
        snprintf(result->message, sizeof(result->message), "状态查询");
        break;

    case REMOTE_CMD_OTA_UPDATE:
        snprintf(result->message, sizeof(result->message), "OTA升级已启动");
        break;

    default:
        snprintf(result->message, sizeof(result->message), "指令已接收");
        break;
    }

    result->result = CTRL_OK;

    /* 调用外部注册的处理函数 */
    if (cmd_handler) {
        result->result = cmd_handler(cmd, params, result);
    }

    return result->result;
}

/* ============ 指令转字符串 ============ */
const char* remote_cmd_to_string(remote_cmd_t cmd)
{
    return remote_cmd_name(cmd);
}

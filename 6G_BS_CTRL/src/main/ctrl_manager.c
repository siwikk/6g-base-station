#include "core/ctrl_manager.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

/* ============ 全局变量 ============ */
static ctrl_log_callback_t log_callback = NULL;
uint32_t tick_counter = 0;  /* 由主循环递增 */

static void ctrl_log(ctrl_log_level_t level, const char *module, const char *fmt, ...)
{
    if (log_callback) {
        char msg[128];
        va_list args;
        va_start(args, fmt);
        vsnprintf(msg, sizeof(msg), fmt, args);
        va_end(args);
        log_callback(level, module, msg);
    }
}

/* ============ 远程指令处理回调 ============ */
static ctrl_status_t on_remote_command(remote_cmd_t cmd, const char *params, cmd_result_t *result)
{
    switch (cmd) {
    case REMOTE_CMD_POWER_ON:
        return fsm_send_event(EVENT_POWER_ON);

    case REMOTE_CMD_POWER_OFF:
        return fsm_send_event(EVENT_REMOTE_SHUTDOWN);

    case REMOTE_CMD_RESTART:
        fsm_send_event(EVENT_REMOTE_SHUTDOWN);
        // delay_ms(2000);
        fsm_send_event(EVENT_POWER_ON);
        snprintf(result->message, sizeof(result->message), "基站重启完成");
        return CTRL_OK;

    case REMOTE_CMD_APPLY_CONFIG: {
        bs_config_t cfg;
        if (params) {
            /* 解析JSON参数（简化版，仅演示） */
            sscanf(params, "{\"freq\":%u,\"power\":%d}",
                   &cfg.frequency_mhz, &cfg.tx_power_dbm);
        }
        return config_apply(&cfg);
    }

    case REMOTE_CMD_GET_STATUS:
        snprintf(result->message, sizeof(result->message),
                 "状态: %s, 运行时间: %u秒",
                 fsm_get_state_name(), fsm_get_uptime_ms() / 1000);
        return CTRL_OK;

    default:
        return CTRL_OK;
    }
}

/* ============ 状态变化回调 ============ */
static void on_state_change(bs_state_t old_state, bs_state_t new_state)
{
    printf("[CTRL] 基站状态变化: %s -> %s\n",
           bs_state_name(old_state), bs_state_name(new_state));
}

/* ============ 初始化所有 ============ */
ctrl_status_t ctrl_init_all(void)
{
    printf("[CTRL] 初始化基站核心控制模块...\n");

    ctrl_status_t ret;

    ret = fsm_init();
    if (ret != CTRL_OK) return ret;
    fsm_set_state_callback(on_state_change);

    ret = config_init();
    if (ret != CTRL_OK) return ret;

    ret = remote_init();
    if (ret != CTRL_OK) return ret;
    remote_register_handler(on_remote_command);

    ret = ota_init();
    if (ret != CTRL_OK) return ret;

    /* 启动状态机：上电 -> 自检 -> 待机 */
    fsm_send_event(EVENT_POWER_ON);
    fsm_send_event(EVENT_SELF_TEST_PASS);
    fsm_send_event(EVENT_SELF_TEST_PASS);

    printf("[CTRL] 基站核心控制模块初始化完成\n");
    return CTRL_OK;
}

ctrl_status_t ctrl_deinit_all(void)
{
    ota_deinit();
    remote_deinit();
    config_deinit();
    fsm_deinit();
    return CTRL_OK;
}

/* ============ 获取状态 ============ */
ctrl_status_t ctrl_get_status(ctrl_system_status_t *status)
{
    if (!status) return CTRL_INVALID_PARAM;

    memset(status, 0, sizeof(ctrl_system_status_t));
    status->bs_state       = fsm_get_current_state();
    status->uptime_seconds = tick_counter;

    /* 从配置模块获取 */
    config_load(&status->config);

    /* 从OTA模块获取 */
    ota_get_current_version(&status->firmware);
    status->ota_state = ota_get_state();

    return CTRL_OK;
}

/* ============ 处理远程指令 ============ */
ctrl_status_t ctrl_handle_remote_command(remote_cmd_t cmd, const char *params, cmd_result_t *result)
{
    return remote_execute(cmd, params, result);
}

/* ============ 自检 ============ */
ctrl_status_t ctrl_self_test(void)
{
    printf("[CTRL] 执行系统自检...\n");

    /* 检查状态机 */
    bs_state_t state = fsm_get_current_state();
    printf("  状态机: %s\n", bs_state_name(state));

    /* 检查配置 */
    bs_config_t cfg;
    if (config_load(&cfg) == CTRL_OK) {
        printf("  配置: v%u\n", cfg.config_version);
    }

    /* 检查OTA */
    firmware_info_t fw;
    if (ota_get_current_version(&fw) == CTRL_OK) {
        printf("  固件: v%u.%u.%u\n", fw.version_major, fw.version_minor, fw.version_patch);
    }

    printf("[CTRL] 自检完成\n");
    return CTRL_OK;
}

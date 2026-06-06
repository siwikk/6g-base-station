#ifndef CTRL_MANAGER_H
#define CTRL_MANAGER_H

#include "core/ctrl_common.h"
#include "core/bs_state.h"
#include "core/bs_config.h"
#include "core/bs_remote.h"
#include "core/bs_ota.h"

/* ============ 系统状态快照 ============ */
typedef struct {
    bs_state_t      bs_state;
    bs_config_t     config;
    firmware_info_t firmware;
    ota_state_t     ota_state;
    uint32_t        uptime_seconds;
    uint32_t        alarm_count;
    uint32_t        connected_users;
    float           cpu_usage;
    float           memory_usage;
} ctrl_system_status_t;

/* 系统运行计时（由主循环每秒递增） */
extern uint32_t tick_counter;

/* ============ API ============ */
ctrl_status_t ctrl_init_all(void);
ctrl_status_t ctrl_deinit_all(void);

/**
 * @brief 获取系统状态快照
 */
ctrl_status_t ctrl_get_status(ctrl_system_status_t *status);

/**
 * @brief 处理远程指令（供网络层调用）
 */
ctrl_status_t ctrl_handle_remote_command(remote_cmd_t cmd, const char *params, cmd_result_t *result);

/**
 * @brief 自检所有模块
 */
ctrl_status_t ctrl_self_test(void);

#endif

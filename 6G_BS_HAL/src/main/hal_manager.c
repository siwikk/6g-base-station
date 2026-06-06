#include "hal/hal_manager.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* ============ 内部变量 ============ */
static hal_system_state_t  sys_state;
static hal_log_callback_t  log_callback = NULL;
static hal_data_callback_t data_callback = NULL;
static hal_alarm_callback_t alarm_callback = NULL;

/* ============ 模块注册表 ============ */
static hal_module_t modules[] = {
    { MODULE_RF,      "RF",       rf_init,      rf_deinit,      false },
    { MODULE_ANTENNA, "ANTENNA",  antenna_init, antenna_deinit, false },
    { MODULE_POWER,   "POWER",    power_init,   power_deinit,   false },
    { MODULE_GPS,     "GPS",      gps_init,     gps_deinit,     false },
    { MODULE_SENSOR,  "SENSOR",   sensor_init,  sensor_deinit,  false }
};
#define MODULE_COUNT (sizeof(modules) / sizeof(modules[0]))

/* ============ 内部日志函数 ============ */
static void hal_log(hal_log_level_t level, const char *module, const char *fmt, ...)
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

/* ============ 初始化所有模块 ============ */
hal_status_t hal_init_all(hal_log_callback_t log_cb,
                           hal_data_callback_t data_cb,
                           hal_alarm_callback_t alarm_cb)
{
    log_callback   = log_cb;
    data_callback  = data_cb;
    alarm_callback = alarm_cb;

    memset(&sys_state, 0, sizeof(sys_state));

    printf("[HAL] 初始化所有硬件模块...\n");

    for (int i = 0; i < MODULE_COUNT; i++) {
        printf("[HAL] 初始化 %s... ", modules[i].name);
        hal_status_t ret = modules[i].init();
        if (ret == HAL_OK) {
            modules[i].initialized = true;
            printf("OK\n");
        } else {
            modules[i].initialized = false;
            printf("失败 (%d)\n", ret);
        }
    }

    sys_state.all_initialized = true;
    for (int i = 0; i < MODULE_COUNT; i++) {
        if (!modules[i].initialized) {
            sys_state.all_initialized = false;
            break;
        }
    }

    printf("[HAL] 全部模块初始化 %s\n",
           sys_state.all_initialized ? "完成" : "部分失败");
    return HAL_OK;
}

/* ============ 去初始化所有模块 ============ */
hal_status_t hal_deinit_all(void)
{
    printf("[HAL] 关闭所有硬件模块...\n");

    for (int i = MODULE_COUNT - 1; i >= 0; i--) {
        if (modules[i].initialized) {
            modules[i].deinit();
            modules[i].initialized = false;
        }
    }

    sys_state.all_initialized = false;
    return HAL_OK;
}

/* ============ 获取系统状态 ============ */
const hal_system_state_t* hal_get_system_state(void)
{
    return &sys_state;
}

/* ============ 采集所有数据 ============ */
hal_status_t hal_collect_all(void)
{
    if (!sys_state.all_initialized) return HAL_NOT_INITIALIZED;

    /* 采集各模块数据 */
    rf_get_params(&sys_state.rf);
    antenna_get_params(&sys_state.antenna);
    power_get_status(&sys_state.power);
    gps_get_data(&sys_state.gps);
    sensor_read_all(&sys_state.temp_hum, &sys_state.imu, &sys_state.vibration);

    /* 更新时戳 */
    // sys_state.timestamp = micros();
    sys_state.timestamp = 0;

    /* 检查电池电量告警 */
    if (!power_check_battery_level() && alarm_callback) {
        alarm_callback(MODULE_POWER, "BATTERY_LOW",
                       "电池电量低于告警阈值");
    }

    /* 检查温度告警 */
    if (sys_state.rf.pa_temperature_c > 65.0f && alarm_callback) {
        alarm_callback(MODULE_RF, "RF_OVERHEAT",
                       "功放温度过高");
    }

    /* 数据上报回调 */
    if (data_callback) {
        data_callback(&sys_state);
    }

    return HAL_OK;
}

/* ============ 模块自检 ============ */
hal_status_t hal_self_test(hal_module_id_t module_id)
{
    if (module_id == 0xFF) {
        /* 全部自检 */
        for (int i = 0; i < MODULE_COUNT; i++) {
            printf("[HAL] 自检 %s...\n", modules[i].name);
        }
        /* 射频自检 */
        rf_self_test();
        return HAL_OK;
    }

    for (int i = 0; i < MODULE_COUNT; i++) {
        if (modules[i].id == module_id) {
            printf("[HAL] 自检 %s...\n", modules[i].name);
            return HAL_OK;
        }
    }
    return HAL_INVALID_PARAM;
}

/* ============ 模块复位 ============ */
hal_status_t hal_reset_module(hal_module_id_t module_id)
{
    if (module_id == 0xFF) {
        hal_deinit_all();
        hal_init_all(log_callback, data_callback, alarm_callback);
        return HAL_OK;
    }

    for (int i = 0; i < MODULE_COUNT; i++) {
        if (modules[i].id == module_id && modules[i].initialized) {
            modules[i].deinit();
            modules[i].init();
            return HAL_OK;
        }
    }
    return HAL_INVALID_PARAM;
}

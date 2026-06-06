#ifndef HAL_MANAGER_H
#define HAL_MANAGER_H

#include "hal/hal_common.h"
#include "hal/hal_rf.h"
#include "hal/hal_antenna.h"
#include "hal/hal_power.h"
#include "hal/hal_gps.h"
#include "hal/hal_sensor.h"

/* ============ HAL 系统状态 ============ */
typedef struct {
    bool            all_initialized;
    rf_params_t     rf;
    antenna_params_t antenna;
    power_status_t  power;
    gps_data_t      gps;
    temp_hum_data_t temp_hum;
    imu_data_t      imu;
    vibration_data_t vibration;
    hal_timestamp_us_t timestamp;
} hal_system_state_t;

/* ============ 回调函数类型 ============ */

/** 数据上报回调：当 HAL 采集到新数据时调用 */
typedef void (*hal_data_callback_t)(const hal_system_state_t *state);

/** 告警回调：当检测到异常时调用 */
typedef void (*hal_alarm_callback_t)(hal_module_id_t module,
                                      const char *alarm_type,
                                      const char *message);

/* ============ HAL 管理器 API ============ */

/**
 * @brief 初始化所有 HAL 模块
 * @param log_cb        日志回调（可NULL）
 * @param data_cb       数据上报回调（可NULL）
 * @param alarm_cb      告警回调（可NULL）
 */
hal_status_t hal_init_all(hal_log_callback_t log_cb,
                           hal_data_callback_t data_cb,
                           hal_alarm_callback_t alarm_cb);

/**
 * @brief 去初始化所有模块
 */
hal_status_t hal_deinit_all(void);

/**
 * @brief 获取所有模块最新状态
 */
const hal_system_state_t* hal_get_system_state(void);

/**
 * @brief 执行一次完整的数据采集（同步）
 */
hal_status_t hal_collect_all(void);

/**
 * @brief 模块自检
 * @param module_id 模块ID，0xFF=全部
 */
hal_status_t hal_self_test(hal_module_id_t module_id);

/**
 * @brief 模块复位
 * @param module_id 模块ID，0xFF=全部
 */
hal_status_t hal_reset_module(hal_module_id_t module_id);

#endif /* HAL_MANAGER_H */

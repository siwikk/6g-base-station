#ifndef HAL_POWER_H
#define HAL_POWER_H

#include "hal/hal_common.h"

/* ============ 电源来源 ============ */
typedef enum {
    POWER_SRC_MAINS,        /* 市电 */
    POWER_SRC_GENERATOR,    /* 发电机 */
    POWER_SRC_BATTERY,      /* 电池 */
    POWER_SRC_UNKNOWN
} power_source_t;

/* ============ 电源状态 ============ */
typedef struct {
    power_source_t source;          /* 当前电源来源 */
    float          voltage_v;       /* 电压 (V) */
    float          current_a;       /* 电流 (A) */
    float          power_w;         /* 功率 (W) */
    uint8_t        battery_soc_pct; /* 电池电量 (%) */
    float          battery_temp_c;  /* 电池温度 (°C) */
    bool           charging;        /* 是否充电中 */
    uint32_t       runtime_hours;   /* 发电机运行时长 (h) */
} power_status_t;

/* ============ 阈值告警 ============ */
#define POWER_BAT_LOW_WARN      30   /* 电池低电量告警 (%) */
#define POWER_BAT_CRITICAL      15   /* 电池严重低电 (%) */
#define POWER_BAT_TEMP_MAX      60   /* 电池最高温度 (°C) */
#define POWER_VOLTAGE_MIN       42   /* 最低电压 (V) */
#define POWER_VOLTAGE_MAX       58   /* 最高电压 (V) */

/* ============ API ============ */
hal_status_t power_init(void);
hal_status_t power_deinit(void);

/**
 * @brief 获取电源状态
 */
hal_status_t power_get_status(power_status_t *status);

/**
 * @brief 切换电源来源
 * @param source 目标电源来源
 */
hal_status_t power_switch_source(power_source_t source);

/**
 * @brief 启动/停止发电机
 */
hal_status_t power_generator_start(void);
hal_status_t power_generator_stop(void);

/**
 * @brief 读取电池电量（库仑计法）
 * @return 剩余电量百分比 (0-100)
 */
uint8_t power_read_battery_soc(void);

/**
 * @brief 读取系统总功耗
 * @return 功率 (W)
 */
float power_read_total_power(void);

/**
 * @brief 低电量检查，触发告警回调
 * @return true=电量正常 false=电量不足
 */
bool power_check_battery_level(void);

#endif /* HAL_POWER_H */

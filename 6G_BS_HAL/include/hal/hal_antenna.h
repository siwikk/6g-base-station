#ifndef HAL_ANTENNA_H
#define HAL_ANTENNA_H

#include "hal/hal_common.h"

/* ============ 天线参数范围 ============ */
#define ANT_AZIMUTH_MIN      0
#define ANT_AZIMUTH_MAX      360
#define ANT_ELEVATION_MIN   -90
#define ANT_ELEVATION_MAX    90
#define ANT_STEP_DELAY_US   1000   /* 步进脉冲间隔 (us) */
#define ANT_CALIB_SPEED_HZ  500    /* 校准时的脉冲频率 (Hz) */

/* ============ 天线状态 ============ */
typedef enum {
    ANT_STATE_RETRACTED,    /* 收起 */
    ANT_STATE_DEPLOYING,    /* 展开中 */
    ANT_STATE_DEPLOYED,     /* 已展开 */
    ANT_STATE_CALIBRATING,  /* 校准中 */
    ANT_STATE_FAULT         /* 故障 */
} antenna_state_t;

/* ============ 天线参数 ============ */
typedef struct {
    float           azimuth_deg;        /* 方位角 (度) */
    float           elevation_deg;      /* 俯仰角 (度) */
    antenna_state_t state;              /* 天线状态 */
    uint8_t         beam_count;         /* 波束数量 */
    float           beam_azimuths[8];   /* 各波束方位角 */
    float           beam_elevations[8]; /* 各波束俯仰角 */
} antenna_params_t;

/* ============ 步进电机轴 ============ */
typedef struct {
    int32_t  current_position;     /* 当前位置 (步数) */
    int32_t  target_position;      /* 目标位置 (步数) */
    uint32_t current_speed_hz;     /* 当前速度 (Hz) */
    uint32_t max_speed_hz;         /* 最大速度 (Hz) */
    uint32_t acceleration;         /* 加速度 (步/s^2) */
    bool     moving;               /* 是否运动中 */
    bool     limit_switch;         /* 限位开关状态 */
} stepper_axis_t;

/* ============ API ============ */
hal_status_t antenna_init(void);
hal_status_t antenna_deinit(void);

/**
 * @brief 设置天线指向
 * @param azimuth  方位角 (0-360°)
 * @param elevation 俯仰角 (-90~90°)
 */
hal_status_t antenna_set_direction(float azimuth, float elevation);

/**
 * @brief 获取天线当前参数
 */
hal_status_t antenna_get_params(antenna_params_t *params);

/**
 * @brief 展开天线
 */
hal_status_t antenna_deploy(void);

/**
 * @brief 收起天线
 */
hal_status_t antenna_retract(void);

/**
 * @brief 校准天线（归零+限位搜索）
 */
hal_status_t antenna_calibrate(void);

/**
 * @brief 设置波束赋形参数
 * @param beam_id   波束ID (0-7)
 * @param azimuth   波束方位角
 * @param elevation 波束俯仰角
 */
hal_status_t antenna_set_beam(uint8_t beam_id, float azimuth, float elevation);

/**
 * @brief 读取限位开关状态
 */
hal_status_t antenna_read_limit_switches(bool *x_limit, bool *y_limit);

#endif /* HAL_ANTENNA_H */

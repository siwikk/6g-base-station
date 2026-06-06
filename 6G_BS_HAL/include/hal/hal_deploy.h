/**
 * @file auto_deploy.h
 * @brief 自动部署/撤收系统 — 一键展开收起天线、自动调平、桅杆升降
 *
 * 算法：多轴联动插补、调平PID控制、限位保护
 *
 * 流程：一键部署指令 → 顺序启动(支腿→调平→桅杆→天线展开) →
 *        各轴按预设轨迹运动 → 传感器反馈闭环 → 到位锁定 → 状态上报
 */

#ifndef AUTO_DEPLOY_H
#define AUTO_DEPLOY_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========== 部署阶段 ========== */

typedef enum {
    DEPLOY_IDLE         = 0,  /**< 空闲 */
    DEPLOY_OUTRIGGER    = 1,  /**< 支腿伸出 */
    DEPLOY_LEVELING     = 2,  /**< 自动调平 */
    DEPLOY_MAST_RAISE   = 3,  /**< 桅杆升起 */
    DEPLOY_ANTENNA_OPEN = 4,  /**< 天线展开 */
    DEPLOY_COMPLETE     = 5,  /**< 部署完成 */
    DEPLOY_ERROR        = 6,  /**< 部署异常 */
    /* 撤收阶段（倒序） */
    RETRACT_ANTENNA_CLOSE = 10, /**< 天线收起 */
    RETRACT_MAST_LOWER    = 11, /**< 桅杆降下 */
    RETRACT_OUTRIGGER     = 12, /**< 支腿收回 */
    RETRACT_COMPLETE      = 13  /**< 撤收完成 */
} deploy_phase_t;

/* ========== 轴定义 ========== */

typedef enum {
    AXIS_OUTRIGGER_FL = 0,  /**< 左前支腿 */
    AXIS_OUTRIGGER_FR = 1,  /**< 右前支腿 */
    AXIS_OUTRIGGER_RL = 2,  /**< 左后支腿 */
    AXIS_OUTRIGGER_RR = 3,  /**< 右后支腿 */
    AXIS_MAST_LIFT    = 4,  /**< 桅杆升降 */
    AXIS_ANTENNA_TILT = 5,  /**< 天线倾角 */
    AXIS_ANTENNA_PAN  = 6,  /**< 天线方位 */
    AXIS_COUNT        = 7
} axis_id_t;

/* ========== 轴参数 ========== */

typedef struct {
    axis_id_t   id;
    const char *name;
    int32_t     current_position;   /**< 当前位置 (步/脉冲) */
    int32_t     target_position;    /**< 目标位置 */
    int32_t     min_limit;          /**< 最小限位 */
    int32_t     max_limit;          /**< 最大限位 */
    int32_t     max_speed;          /**< 最大速度 (脉冲/秒) */
    int32_t     acceleration;       /**< 加速度 (脉冲/秒²) */
    int32_t     current_speed;      /**< 当前速度 */
    bool        moving;             /**< 是否运动中 */
    bool        homed;              /**< 是否已回零 */
    bool        limit_triggered;    /**< 限位触发 */
    bool        error;              /**< 错误状态 */
} axis_config_t;

/* ========== 调平传感器数据 ========== */

typedef struct {
    float roll_deg;     /**< 横滚角 (度) */
    float pitch_deg;    /**< 俯仰角 (度) */
    bool  is_level;     /**< 是否水平 (误差<0.1°) */
} leveling_data_t;

/* ========== 部署状态 ========== */

typedef struct {
    deploy_phase_t phase;           /**< 当前阶段 */
    float          progress_pct;    /**< 当前阶段进度 (0-100%) */
    axis_config_t  axes[AXIS_COUNT]; /**< 各轴状态 */
    leveling_data_t leveling;       /**< 调平数据 */
    bool           deployed;        /**< 是否已部署 */
    char           error_msg[128];  /**< 错误信息 */
} deploy_status_t;

/* ========== 回调类型 ========== */

typedef void (*deploy_status_callback_t)(const deploy_status_t *status);

/* ========== API 函数声明 ========== */

/**
 * @brief 初始化自动部署系统
 * @param callback 状态变化回调
 * @return 0=成功
 */
int auto_deploy_init(deploy_status_callback_t callback);

/**
 * @brief 一键部署
 * @return 0=指令已接受, -1=忙, -2=已部署
 */
int auto_deploy_start(void);

/**
 * @brief 一键撤收
 * @return 0=指令已接受, -1=忙, -2=未部署
 */
int auto_deploy_retract(void);

/**
 * @brief 紧急停止
 * @return 0=成功
 */
int auto_deploy_emergency_stop(void);

/**
 * @brief 获取当前部署状态
 * @param status 输出参数
 * @return 0=成功
 */
int auto_deploy_get_status(deploy_status_t *status);

/**
 * @brief 手动控制指定轴
 * @param axis_id 轴ID
 * @param target  目标位置
 * @param speed   运动速度
 * @return 0=成功
 */
int auto_deploy_manual_move(axis_id_t axis_id, int32_t target, int32_t speed);

/**
 * @brief 执行调平校准
 * @return 0=成功
 */
int auto_deploy_leveling(void);

/**
 * @brief 部署主循环 (需周期性调用，例如每10ms)
 */
void auto_deploy_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* AUTO_DEPLOY_H */

/**
 * @file auto_deploy.c
 * @brief 自动部署/撤收系统 — 实现
 *
 * 多轴联动插补：梯形加减速曲线规划
 * 调平控制：PID 闭环控制
 * 限位保护：软件+硬件双重保护
 */

#include "hal_deploy.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* ========== 梯形加减速状态 ========== */

typedef enum {
    TRAPEZOID_ACCEL = 0,  /**< 加速阶段 */
    TRAPEZOID_CONST = 1,  /**< 匀速阶段 */
    TRAPEZOID_DECEL = 2,  /**< 减速阶段 */
    TRAPEZOID_DONE  = 3   /**< 完成 */
} trapezoid_phase_t;

/** 梯形加减速规划器 */
typedef struct {
    trapezoid_phase_t phase;
    int32_t total_distance;
    int32_t accel_distance;
    int32_t traveled;
    int32_t current_speed;
    int32_t max_speed;
    int32_t acceleration;
    int32_t tick_count;
} trapezoid_planner_t;

/* ========== 调平PID控制器 ========== */

typedef struct {
    float kp, ki, kd;
    float setpoint;
    float integral;
    float prev_error;
    float output_min, output_max;
} pid_controller_t;

static void pid_init(pid_controller_t *pid, float kp, float ki, float kd,
                     float out_min, float out_max) {
    pid->kp = kp; pid->ki = ki; pid->kd = kd;
    pid->setpoint = 0.0f;
    pid->integral = 0.0f;
    pid->prev_error = 0.0f;
    pid->output_min = out_min;
    pid->output_max = out_max;
}

static float pid_compute(pid_controller_t *pid, float measurement) {
    float error = pid->setpoint - measurement;
    pid->integral += error;

    /* 积分限幅 */
    float i_max = pid->output_max / (pid->ki + 0.001f);
    if (pid->integral > i_max)  pid->integral = i_max;
    if (pid->integral < -i_max) pid->integral = -i_max;

    float derivative = error - pid->prev_error;
    pid->prev_error = error;

    float output = pid->kp * error + pid->ki * pid->integral + pid->kd * derivative;

    /* 输出限幅 */
    if (output > pid->output_max) output = pid->output_max;
    if (output < pid->output_min) output = pid->output_min;

    return output;
}

/* ========== 模块内部状态 ========== */

static struct {
    bool initialized;
    deploy_status_t status;
    deploy_status_callback_t callback;
    trapezoid_planner_t planners[AXIS_COUNT];
    pid_controller_t level_pid_roll;
    pid_controller_t level_pid_pitch;
    bool emergency_stop;
    int tick_counter;
} g_deploy = {0};

/* ========== 梯形加减速规划 ========== */

static void trapezoid_init(trapezoid_planner_t *tp, int32_t distance,
                           int32_t max_speed, int32_t accel) {
    memset(tp, 0, sizeof(*tp));
    tp->total_distance = abs(distance);
    tp->max_speed = max_speed;
    tp->acceleration = accel;

    /* 计算加速距离: v_max^2 / (2*a) */
    tp->accel_distance = (max_speed * max_speed) / (2 * accel);

    /* 如果总距离小于2倍加速距离，则无法达到最大速度 */
    if (tp->total_distance < 2 * tp->accel_distance) {
        tp->accel_distance = tp->total_distance / 2;
        tp->max_speed = (int32_t)sqrtf(2.0f * accel * tp->accel_distance);
    }

    tp->phase = TRAPEZOID_ACCEL;
}

/**
 * 梯形加减速更新 — 返回本周期应走的步数
 */
static int32_t trapezoid_update(trapezoid_planner_t *tp) {
    if (tp->phase == TRAPEZOID_DONE) return 0;

    int32_t remaining = tp->total_distance - tp->traveled;
    int32_t decel_start = tp->total_distance - tp->accel_distance;

    switch (tp->phase) {
        case TRAPEZOID_ACCEL:
            tp->current_speed += tp->acceleration;
            if (tp->current_speed >= tp->max_speed) {
                tp->current_speed = tp->max_speed;
            }
            if (tp->traveled >= tp->accel_distance) {
                tp->phase = TRAPEZOID_CONST;
            }
            break;

        case TRAPEZOID_CONST:
            if (tp->traveled >= decel_start) {
                tp->phase = TRAPEZOID_DECEL;
            }
            break;

        case TRAPEZOID_DECEL:
            tp->current_speed -= tp->acceleration;
            if (tp->current_speed <= tp->acceleration) {
                tp->current_speed = tp->acceleration;
            }
            break;

        default:
            break;
    }

    int32_t step = (remaining >= tp->current_speed) ? tp->current_speed : remaining;
    tp->traveled += step;

    if (tp->traveled >= tp->total_distance) {
        tp->phase = TRAPEZOID_DONE;
        tp->current_speed = 0;
    }

    return step;
}

/* ========== API 实现 ========== */

int auto_deploy_init(deploy_status_callback_t callback) {
    memset(&g_deploy.status, 0, sizeof(deploy_status_t));
    g_deploy.callback = callback;
    g_deploy.emergency_stop = false;
    g_deploy.tick_counter = 0;

    /* 初始化各轴参数 */
    axis_config_t *axes = g_deploy.status.axes;

    /* 支腿 (单位: 脉冲) */
    for (int i = 0; i < 4; i++) {
        axes[i].id = (axis_id_t)i;
        axes[i].name = (i == 0) ? "左前支腿" : (i == 1) ? "右前支腿" :
                       (i == 2) ? "左后支腿" : "右后支腿";
        axes[i].current_position = 0;
        axes[i].target_position = 0;
        axes[i].min_limit = -50000;
        axes[i].max_limit = 0;
        axes[i].max_speed = 2000;
        axes[i].acceleration = 500;
        axes[i].current_speed = 0;
        axes[i].moving = false;
        axes[i].homed = true;
        axes[i].limit_triggered = false;
        axes[i].error = false;
    }

    /* 桅杆 */
    axes[AXIS_MAST_LIFT].id = AXIS_MAST_LIFT;
    axes[AXIS_MAST_LIFT].name = "桅杆升降";
    axes[AXIS_MAST_LIFT].min_limit = 0;
    axes[AXIS_MAST_LIFT].max_limit = 200000;
    axes[AXIS_MAST_LIFT].max_speed = 1000;
    axes[AXIS_MAST_LIFT].acceleration = 200;
    axes[AXIS_MAST_LIFT].homed = true;

    /* 天线倾角 */
    axes[AXIS_ANTENNA_TILT].id = AXIS_ANTENNA_TILT;
    axes[AXIS_ANTENNA_TILT].name = "天线倾角";
    axes[AXIS_ANTENNA_TILT].min_limit = -9000;
    axes[AXIS_ANTENNA_TILT].max_limit = 9000;
    axes[AXIS_ANTENNA_TILT].max_speed = 500;
    axes[AXIS_ANTENNA_TILT].acceleration = 100;
    axes[AXIS_ANTENNA_TILT].homed = true;

    /* 天线方位 */
    axes[AXIS_ANTENNA_PAN].id = AXIS_ANTENNA_PAN;
    axes[AXIS_ANTENNA_PAN].name = "天线方位";
    axes[AXIS_ANTENNA_PAN].min_limit = -18000;
    axes[AXIS_ANTENNA_PAN].max_limit = 18000;
    axes[AXIS_ANTENNA_PAN].max_speed = 800;
    axes[AXIS_ANTENNA_PAN].acceleration = 150;
    axes[AXIS_ANTENNA_PAN].homed = true;

    /* 初始化调平PID */
    pid_init(&g_deploy.level_pid_roll,  2.0f, 0.01f, 0.5f, -500.0f, 500.0f);
    pid_init(&g_deploy.level_pid_pitch, 2.0f, 0.01f, 0.5f, -500.0f, 500.0f);

    g_deploy.status.leveling.is_level = false;
    g_deploy.initialized = true;
    printf("[Deploy] 初始化完成, 轴数=%d\n", AXIS_COUNT);
    return 0;
}

int auto_deploy_start(void) {
    if (!g_deploy.initialized) return -1;
    if (g_deploy.status.phase != DEPLOY_IDLE && g_deploy.status.phase != DEPLOY_COMPLETE) return -1;
    if (g_deploy.status.deployed) return -2;

    g_deploy.emergency_stop = false;
    g_deploy.status.phase = DEPLOY_OUTRIGGER;
    g_deploy.status.progress_pct = 0.0f;

    /* 规划支腿伸出 */
    for (int i = 0; i < 4; i++) {
        axis_config_t *ax = &g_deploy.status.axes[i];
        ax->target_position = ax->min_limit; /* 伸出到下限位 */
        ax->moving = true;
        trapezoid_init(&g_deploy.planners[i],
                       abs(ax->target_position - ax->current_position),
                       ax->max_speed, ax->acceleration);
    }

    printf("[Deploy] 一键部署启动\n");
    return 0;
}

int auto_deploy_retract(void) {
    if (!g_deploy.initialized) return -1;
    if (!g_deploy.status.deployed) return -2;

    g_deploy.emergency_stop = false;
    g_deploy.status.phase = RETRACT_ANTENNA_CLOSE;
    g_deploy.status.progress_pct = 0.0f;

    printf("[Deploy] 一键撤收启动\n");
    return 0;
}

int auto_deploy_emergency_stop(void) {
    g_deploy.emergency_stop = true;
    g_deploy.status.phase = DEPLOY_ERROR;
    snprintf(g_deploy.status.error_msg, sizeof(g_deploy.status.error_msg),
             "紧急停止触发");

    /* 停止所有轴 */
    for (int i = 0; i < AXIS_COUNT; i++) {
        g_deploy.status.axes[i].moving = false;
        g_deploy.planners[i].phase = TRAPEZOID_DONE;
    }

    printf("[Deploy] 紧急停止!\n");
    return 0;
}

int auto_deploy_get_status(deploy_status_t *status) {
    if (!g_deploy.initialized || !status) return -1;
    memcpy(status, &g_deploy.status, sizeof(deploy_status_t));
    return 0;
}

int auto_deploy_manual_move(axis_id_t axis_id, int32_t target, int32_t speed) {
    if (!g_deploy.initialized || axis_id >= AXIS_COUNT) return -1;

    axis_config_t *ax = &g_deploy.status.axes[axis_id];

    /* 限位检查 */
    if (target < ax->min_limit || target > ax->max_limit) {
        return -2;
    }

    ax->target_position = target;
    ax->moving = true;
    int32_t real_speed = (speed > 0) ? speed : ax->max_speed;
    trapezoid_init(&g_deploy.planners[axis_id],
                   abs(target - ax->current_position),
                   real_speed, ax->acceleration);

    return 0;
}

int auto_deploy_leveling(void) {
    if (!g_deploy.initialized) return -1;

    g_deploy.status.phase = DEPLOY_LEVELING;
    printf("[Deploy] 开始自动调平...\n");
    return 0;
}

void auto_deploy_tick(void) {
    if (!g_deploy.initialized || g_deploy.emergency_stop) return;

    g_deploy.tick_counter++;
    deploy_phase_t phase = g_deploy.status.phase;

    /* ===== 部署阶段 ===== */
    if (phase == DEPLOY_OUTRIGGER) {
        bool all_done = true;
        for (int i = 0; i < 4; i++) {
            if (g_deploy.status.axes[i].moving) {
                int32_t step = trapezoid_update(&g_deploy.planners[i]);
                g_deploy.status.axes[i].current_position -= step;
                if (g_deploy.planners[i].phase != TRAPEZOID_DONE) {
                    all_done = false;
                } else {
                    g_deploy.status.axes[i].moving = false;
                }
            }
        }
        if (all_done) {
            g_deploy.status.phase = DEPLOY_LEVELING;
            printf("[Deploy] 支腿伸出完成, 进入调平阶段\n");
        }
    }
    else if (phase == DEPLOY_LEVELING) {
        /* 模拟调平传感器数据 */
        leveling_data_t *lv = &g_deploy.status.leveling;
        lv->roll_deg  = 0.5f * sinf(g_deploy.tick_counter * 0.1f) * expf(-g_deploy.tick_counter * 0.02f);
        lv->pitch_deg = 0.3f * cosf(g_deploy.tick_counter * 0.1f) * expf(-g_deploy.tick_counter * 0.02f);

        /* PID 调平 */
        float roll_corr  = pid_compute(&g_deploy.level_pid_roll,  lv->roll_deg);
        float pitch_corr = pid_compute(&g_deploy.level_pid_pitch, lv->pitch_deg);

        /* 将PID输出映射到支腿位置修正 */
        g_deploy.status.axes[AXIS_OUTRIGGER_FL].current_position += (int32_t)(roll_corr + pitch_corr);
        g_deploy.status.axes[AXIS_OUTRIGGER_FR].current_position += (int32_t)(-roll_corr + pitch_corr);
        g_deploy.status.axes[AXIS_OUTRIGGER_RL].current_position += (int32_t)(roll_corr - pitch_corr);
        g_deploy.status.axes[AXIS_OUTRIGGER_RR].current_position += (int32_t)(-roll_corr - pitch_corr);

        lv->is_level = (fabsf(lv->roll_deg) < 0.1f && fabsf(lv->pitch_deg) < 0.1f);

        if (lv->is_level && g_deploy.tick_counter > 50) {
            g_deploy.status.phase = DEPLOY_MAST_RAISE;
            printf("[Deploy] 调平完成 (roll=%.2f°, pitch=%.2f°)\n", lv->roll_deg, lv->pitch_deg);
        }
    }
    else if (phase == DEPLOY_MAST_RAISE) {
        axis_config_t *mast = &g_deploy.status.axes[AXIS_MAST_LIFT];
        if (!mast->moving) {
            mast->target_position = mast->max_limit;
            mast->moving = true;
            trapezoid_init(&g_deploy.planners[AXIS_MAST_LIFT],
                           mast->max_limit - mast->current_position,
                           mast->max_speed, mast->acceleration);
        }
        int32_t step = trapezoid_update(&g_deploy.planners[AXIS_MAST_LIFT]);
        mast->current_position += step;
        if (g_deploy.planners[AXIS_MAST_LIFT].phase == TRAPEZOID_DONE) {
            mast->moving = false;
            g_deploy.status.phase = DEPLOY_ANTENNA_OPEN;
            printf("[Deploy] 桅杆升起完成, 高度=%d\n", mast->current_position);
        }
    }
    else if (phase == DEPLOY_ANTENNA_OPEN) {
        /* 天线展开到预设角度 */
        axis_config_t *tilt = &g_deploy.status.axes[AXIS_ANTENNA_TILT];
        if (!tilt->moving) {
            tilt->target_position = 4500; /* 45° 仰角 */
            tilt->moving = true;
            trapezoid_init(&g_deploy.planners[AXIS_ANTENNA_TILT],
                           4500, tilt->max_speed, tilt->acceleration);
        }
        int32_t step = trapezoid_update(&g_deploy.planners[AXIS_ANTENNA_TILT]);
        tilt->current_position += step;
        if (g_deploy.planners[AXIS_ANTENNA_TILT].phase == TRAPEZOID_DONE) {
            tilt->moving = false;
            g_deploy.status.phase = DEPLOY_COMPLETE;
            g_deploy.status.progress_pct = 100.0f;
            g_deploy.status.deployed = true;
            printf("[Deploy] 部署完成!\n");
        }
    }
    /* ===== 撤收阶段（倒序） ===== */
    else if (phase == RETRACT_ANTENNA_CLOSE) {
        axis_config_t *tilt = &g_deploy.status.axes[AXIS_ANTENNA_TILT];
        if (!tilt->moving) {
            tilt->target_position = 0;
            tilt->moving = true;
            trapezoid_init(&g_deploy.planners[AXIS_ANTENNA_TILT],
                           abs(tilt->current_position), tilt->max_speed, tilt->acceleration);
        }
        int32_t step = trapezoid_update(&g_deploy.planners[AXIS_ANTENNA_TILT]);
        tilt->current_position -= step;
        if (g_deploy.planners[AXIS_ANTENNA_TILT].phase == TRAPEZOID_DONE) {
            tilt->moving = false;
            g_deploy.status.phase = RETRACT_MAST_LOWER;
        }
    }
    else if (phase == RETRACT_MAST_LOWER) {
        axis_config_t *mast = &g_deploy.status.axes[AXIS_MAST_LIFT];
        if (!mast->moving) {
            mast->target_position = 0;
            mast->moving = true;
            trapezoid_init(&g_deploy.planners[AXIS_MAST_LIFT],
                           mast->current_position, mast->max_speed, mast->acceleration);
        }
        int32_t step = trapezoid_update(&g_deploy.planners[AXIS_MAST_LIFT]);
        mast->current_position -= step;
        if (g_deploy.planners[AXIS_MAST_LIFT].phase == TRAPEZOID_DONE) {
            mast->moving = false;
            g_deploy.status.phase = RETRACT_OUTRIGGER;
        }
    }
    else if (phase == RETRACT_OUTRIGGER) {
        bool all_done = true;
        for (int i = 0; i < 4; i++) {
            if (g_deploy.status.axes[i].current_position < 0) {
                g_deploy.status.axes[i].current_position += 100;
                all_done = false;
            }
        }
        if (all_done) {
            g_deploy.status.phase = RETRACT_COMPLETE;
            g_deploy.status.progress_pct = 100.0f;
            g_deploy.status.deployed = false;
            printf("[Deploy] 撤收完成!\n");
        }
    }

    /* 回调通知 */
    if (g_deploy.callback) {
        g_deploy.callback(&g_deploy.status);
    }
}

#include "hal/hal_antenna.h"
#include "hal/hal_common.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* ============ 内部变量 ============ */
static bool            ant_initialized = false;
static antenna_params_t ant_params;
static stepper_axis_t   ant_axis_x;  /* 方位角轴 */
static stepper_axis_t   ant_axis_y;  /* 俯仰角轴 */

/* 步进电机角度 -> 步数换算 */
#define STEPS_PER_DEG_AZIMUTH   200   /* 方位角每度步数 */
#define STEPS_PER_DEG_ELEVATION 100   /* 俯仰角每度步数 */

/* ============ 静态函数 ============ */
static void     stepper_move_to(stepper_axis_t *axis, int32_t target);
static void     stepper_step(stepper_axis_t *axis);
static int32_t  angle_to_steps_azimuth(float deg);
static int32_t  angle_to_steps_elevation(float deg);
static float    steps_to_angle_azimuth(int32_t steps);
static float    steps_to_angle_elevation(int32_t steps);

/* ============ 初始化 ============ */
hal_status_t antenna_init(void)
{
    if (ant_initialized) return HAL_OK;

    printf("[ANT] 初始化天线控制系统...\n");

    /* 初始化步进电机引脚 */
    // gpio_set_mode(PIN_ANT_STEP,   GPIO_OUTPUT);
    // gpio_set_mode(PIN_ANT_DIR,    GPIO_OUTPUT);
    // gpio_set_mode(PIN_ANT_ENABLE, GPIO_OUTPUT);
    // gpio_set_mode(PIN_ANT_LIMIT_X, GPIO_INPUT_PULLUP);
    // gpio_set_mode(PIN_ANT_LIMIT_Y, GPIO_INPUT_PULLUP);

    /* 电机默认关闭 */
    // gpio_write(PIN_ANT_ENABLE, 0);

    /* 初始化轴参数 */
    memset(&ant_axis_x, 0, sizeof(stepper_axis_t));
    ant_axis_x.max_speed_hz  = 2000;
    ant_axis_x.acceleration  = 500;

    memset(&ant_axis_y, 0, sizeof(stepper_axis_t));
    ant_axis_y.max_speed_hz  = 1000;
    ant_axis_y.acceleration  = 300;

    /* 默认参数 */
    ant_params.azimuth_deg   = 0;
    ant_params.elevation_deg = 0;
    ant_params.state         = ANT_STATE_RETRACTED;
    ant_params.beam_count    = 1;
    ant_params.beam_azimuths[0]   = 0;
    ant_params.beam_elevations[0] = 0;

    ant_initialized = true;
    printf("[ANT] 天线初始化完成\n");
    return HAL_OK;
}

hal_status_t antenna_deinit(void)
{
    if (!ant_initialized) return HAL_OK;
    // gpio_write(PIN_ANT_ENABLE, 0);
    ant_initialized = false;
    return HAL_OK;
}

/* ============ 设置天线方向 ============ */
hal_status_t antenna_set_direction(float azimuth, float elevation)
{
    if (!ant_initialized) return HAL_NOT_INITIALIZED;
    if (azimuth < ANT_AZIMUTH_MIN || azimuth > ANT_AZIMUTH_MAX ||
        elevation < ANT_ELEVATION_MIN || elevation > ANT_ELEVATION_MAX)
        return HAL_INVALID_PARAM;

    int32_t target_x = angle_to_steps_azimuth(azimuth);
    int32_t target_y = angle_to_steps_elevation(elevation);

    ant_axis_x.target_position = target_x;
    ant_axis_y.target_position = target_y;

    /* 使能电机 */
    // gpio_write(PIN_ANT_ENABLE, 1);
    ant_axis_x.moving = true;
    ant_axis_y.moving = true;

    /* 执行梯形加减速运动 */
    while (ant_axis_x.moving || ant_axis_y.moving) {
        if (ant_axis_x.moving) stepper_move_to(&ant_axis_x, target_x);
        if (ant_axis_y.moving) stepper_move_to(&ant_axis_y, target_y);
        // delay_us(ANT_STEP_DELAY_US);
    }

    /* 关闭使能以省电 */
    // gpio_write(PIN_ANT_ENABLE, 0);

    ant_params.azimuth_deg   = azimuth;
    ant_params.elevation_deg = elevation;

    printf("[ANT] 天线指向: 方位=%.1f°, 俯仰=%.1f°\n", azimuth, elevation);
    return HAL_OK;
}

/* ============ 获取天线参数 ============ */
hal_status_t antenna_get_params(antenna_params_t *params)
{
    if (!ant_initialized) return HAL_NOT_INITIALIZED;
    if (!params) return HAL_INVALID_PARAM;

    /* 更新限位开关状态 */
    // ant_axis_x.limit_switch = !gpio_read(PIN_ANT_LIMIT_X);
    // ant_axis_y.limit_switch = !gpio_read(PIN_ANT_LIMIT_Y);

    ant_params.beam_count = 1;
    memcpy(params, &ant_params, sizeof(antenna_params_t));
    return HAL_OK;
}

/* ============ 展开天线 ============ */
hal_status_t antenna_deploy(void)
{
    if (!ant_initialized) return HAL_NOT_INITIALIZED;

    ant_params.state = ANT_STATE_DEPLOYING;
    printf("[ANT] 展开天线...\n");

    /* 1. 先校准回零 */
    antenna_calibrate();

    /* 2. 运动到默认工作位置 */
    antenna_set_direction(120.0f, 5.0f);

    ant_params.state = ANT_STATE_DEPLOYED;
    printf("[ANT] 天线已展开\n");
    return HAL_OK;
}

/* ============ 收起天线 ============ */
hal_status_t antenna_retract(void)
{
    if (!ant_initialized) return HAL_NOT_INITIALIZED;

    ant_params.state = ANT_STATE_RETRACTED;
    /* 运动到收纳位置 */
    antenna_set_direction(0, -90);
    printf("[ANT] 天线已收起\n");
    return HAL_OK;
}

/* ============ 校准（归零搜索） ============ */
hal_status_t antenna_calibrate(void)
{
    printf("[ANT] 开始校准，搜索限位开关...\n");

    /* 先向负方向运动，直到触发限位 */
    // gpio_write(PIN_ANT_DIR, 0);  /* 负方向 */
    // for (int i = 0; i < 5000; i++) {
    //     gpio_write(PIN_ANT_STEP, 1);
    //     delay_us(ANT_STEP_DELAY_US);
    //     gpio_write(PIN_ANT_STEP, 0);
    //     delay_us(ANT_STEP_DELAY_US);
    //     if (!gpio_read(PIN_ANT_LIMIT_X) || !gpio_read(PIN_ANT_LIMIT_Y)) break;
    // }

    /* 归零位置计数 */
    ant_axis_x.current_position = 0;
    ant_axis_y.current_position = 0;
    ant_params.azimuth_deg   = 0;
    ant_params.elevation_deg = 0;

    printf("[ANT] 校准完成\n");
    return HAL_OK;
}

/* ============ 设置波束 ============ */
hal_status_t antenna_set_beam(uint8_t beam_id, float azimuth, float elevation)
{
    if (!ant_initialized) return HAL_NOT_INITIALIZED;
    if (beam_id >= 8) return HAL_INVALID_PARAM;

    ant_params.beam_azimuths[beam_id]   = azimuth;
    ant_params.beam_elevations[beam_id] = elevation;
    if (beam_id + 1 > ant_params.beam_count)
        ant_params.beam_count = beam_id + 1;

    printf("[ANT] 波束%d: 方位=%.1f°, 俯仰=%.1f°\n", beam_id, azimuth, elevation);
    return HAL_OK;
}

/* ============ 读取限位开关 ============ */
hal_status_t antenna_read_limit_switches(bool *x_limit, bool *y_limit)
{
    if (!ant_initialized) return HAL_NOT_INITIALIZED;
    // *x_limit = !gpio_read(PIN_ANT_LIMIT_X);
    // *y_limit = !gpio_read(PIN_ANT_LIMIT_Y);
    *x_limit = false;
    *y_limit = false;
    return HAL_OK;
}

/* ============ 步进电机梯形加减速控制 ============ */
static void stepper_move_to(stepper_axis_t *axis, int32_t target)
{
    int32_t delta = target - axis->current_position;
    if (delta == 0) {
        axis->moving = false;
        return;
    }

    /* 方向 */
    // gpio_write(PIN_ANT_DIR, delta > 0 ? 1 : 0);

    /* 梯形加减速 */
    int32_t remaining = abs(delta);
    uint32_t speed = axis->current_speed_hz;

    /* 加速阶段 */
    if (speed < axis->max_speed_hz && remaining > 100) {
        speed += axis->acceleration;
        if (speed > axis->max_speed_hz) speed = axis->max_speed_hz;
    }

    /* 减速阶段（剩余步数少于减速距离） */
    uint32_t decel_steps = (speed * speed) / (2 * axis->acceleration);
    if ((uint32_t)remaining <= decel_steps && speed > 100) {
        speed -= axis->acceleration;
        if (speed < 100) speed = 100;
    }

    axis->current_speed_hz = speed;

    /* 输出一个步进脉冲 */
    // gpio_write(PIN_ANT_STEP, 1);
    // delay_us(500000 / speed);
    // gpio_write(PIN_ANT_STEP, 0);

    /* 更新位置 */
    if (delta > 0) axis->current_position++;
    else           axis->current_position--;
}

/* ============ 角度 <-> 步数 换算 ============ */
static int32_t angle_to_steps_azimuth(float deg)
{
    return (int32_t)(deg * STEPS_PER_DEG_AZIMUTH);
}

static int32_t angle_to_steps_elevation(float deg)
{
    return (int32_t)(deg * STEPS_PER_DEG_ELEVATION);
}

static float steps_to_angle_azimuth(int32_t steps)
{
    return (float)steps / STEPS_PER_DEG_AZIMUTH;
}

static float steps_to_angle_elevation(int32_t steps)
{
    return (float)steps / STEPS_PER_DEG_ELEVATION;
}

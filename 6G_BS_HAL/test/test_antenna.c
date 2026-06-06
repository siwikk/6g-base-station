#include "hal/hal_antenna.h"
#include <stdio.h>

extern int total_tests, passed_tests;
#define ASSERT(cond, msg) do { total_tests++; if (!(cond)) printf("  [FAIL] %s\n", msg); else { printf("  [PASS] %s\n", msg); passed_tests++; } } while(0)

void test_antenna_all(void)
{
    printf("--- 天线控制模块测试 ---\n");

    antenna_params_t params;

    ASSERT(antenna_init() == HAL_OK, "天线初始化");
    ASSERT(antenna_get_params(&params) == HAL_OK, "获取天线参数");
    ASSERT(params.state == ANT_STATE_RETRACTED, "初始状态: 收起");

    /* 设置方向 */
    ASSERT(antenna_set_direction(180, 10) == HAL_OK, "设置方向 180°,10°");
    ASSERT(antenna_get_params(&params) == HAL_OK, "重新获取参数");
    ASSERT(params.azimuth_deg == 180, "方位角 180°");
    ASSERT(params.elevation_deg == 10, "俯仰角 10°");

    /* 参数范围校验 */
    ASSERT(antenna_set_direction(400, 0) == HAL_INVALID_PARAM, "方位角超出范围拒绝");
    ASSERT(antenna_set_direction(0, -100) == HAL_INVALID_PARAM, "俯仰角超出范围拒绝");

    /* 展开/收起 */
    ASSERT(antenna_deploy() == HAL_OK, "展开天线");
    ASSERT(antenna_get_params(&params) == HAL_OK, "获取展开后参数");
    ASSERT(params.state == ANT_STATE_DEPLOYED, "状态: 已展开");

    ASSERT(antenna_retract() == HAL_OK, "收起天线");

    /* 校准 */
    ASSERT(antenna_calibrate() == HAL_OK, "校准天线");

    /* 波束设置 */
    ASSERT(antenna_set_beam(0, 30, 5) == HAL_OK, "设置波束0");
    ASSERT(antenna_set_beam(1, 60, 8) == HAL_OK, "设置波束1");
    ASSERT(antenna_set_beam(8, 0, 0) == HAL_INVALID_PARAM, "波束ID超出范围拒绝");

    antenna_deinit();
    printf("\n");
}

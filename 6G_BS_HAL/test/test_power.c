#include "hal/hal_power.h"
#include <stdio.h>

extern int total_tests, passed_tests;
#define ASSERT(cond, msg) do { total_tests++; if (!(cond)) printf("  [FAIL] %s\n", msg); else { printf("  [PASS] %s\n", msg); passed_tests++; } } while(0)

void test_power_all(void)
{
    printf("--- 电源管理模块测试 ---\n");

    power_status_t status;

    ASSERT(power_init() == HAL_OK, "电源初始化");
    ASSERT(power_get_status(&status) == HAL_OK, "获取电源状态");

    /* 电源切换 */
    ASSERT(power_switch_source(POWER_SRC_MAINS) == HAL_OK, "切换到市电");
    ASSERT(power_get_status(&status) == HAL_OK, "获取切换后状态");
    ASSERT(status.source == POWER_SRC_MAINS, "来源: 市电");

    ASSERT(power_switch_source(POWER_SRC_BATTERY) == HAL_OK, "切换到电池");
    ASSERT(power_get_status(&status) == HAL_OK, "获取切换后状态");
    ASSERT(status.source == POWER_SRC_BATTERY, "来源: 电池");

    /* 发电机 */
    ASSERT(power_generator_start() == HAL_OK, "启动发电机");
    ASSERT(power_generator_stop() == HAL_OK, "停止发电机");

    /* 电池电量 */
    uint8_t soc = power_read_battery_soc();
    ASSERT(soc <= 100 && soc > 0, "电量读数在有效范围");

    /* 低电量检查 */
    bool ok = power_check_battery_level();
    ASSERT(ok == true, "电量正常");

    /* 无效参数 */
    ASSERT(power_switch_source((power_source_t)99) == HAL_INVALID_PARAM, "无效电源来源拒绝");

    power_deinit();
    printf("\n");
}

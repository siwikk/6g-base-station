#include "hal/hal_rf.h"
#include <stdio.h>

extern int total_tests, passed_tests;
#define ASSERT(cond, msg) do { total_tests++; if (!(cond)) printf("  [FAIL] %s\n", msg); else { printf("  [PASS] %s\n", msg); passed_tests++; } } while(0)

void test_rf_all(void)
{
    printf("--- 射频模块测试 ---\n");

    rf_params_t params;

    /* 初始化 */
    ASSERT(rf_init() == HAL_OK, "RF初始化");

    /* 默认参数 */
    ASSERT(rf_get_params(&params) == HAL_OK, "RF获取参数");
    ASSERT(params.frequency_mhz == 7125, "默认频点 7125MHz");
    ASSERT(params.state == RF_STATE_STANDBY, "默认状态 STANDBY");

    /* 设置频点 */
    ASSERT(rf_set_frequency(7500) == HAL_OK, "设置频点 7500MHz");
    ASSERT(rf_get_params(&params) == HAL_OK, "重新获取参数");
    ASSERT(params.frequency_mhz == 7500, "频点已更新");

    /* 设置功率 */
    ASSERT(rf_set_tx_power(40) == HAL_OK, "设置功率 40dBm");

    /* 参数范围校验 */
    ASSERT(rf_set_frequency(5000) == HAL_INVALID_PARAM, "频点过低拒绝");
    ASSERT(rf_set_frequency(9000) == HAL_INVALID_PARAM, "频点过高拒绝");
    ASSERT(rf_set_tx_power(10) == HAL_INVALID_PARAM, "功率过低拒绝");
    ASSERT(rf_set_tx_power(50) == HAL_INVALID_PARAM, "功率过高拒绝");

    /* 自检 */
    ASSERT(rf_self_test() == HAL_OK, "RF自检通过");

    /* 发射控制 */
    ASSERT(rf_set_tx_enable(true) == HAL_OK, "开启发射");
    ASSERT(rf_set_tx_enable(false) == HAL_OK, "关闭发射");

    /* 未初始化 */
    rf_deinit();
    ASSERT(rf_get_params(&params) == HAL_NOT_INITIALIZED, "未初始化时拒绝操作");

    rf_init();
    printf("\n");
}

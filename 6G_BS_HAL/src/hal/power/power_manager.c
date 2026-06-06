#include "hal/hal_power.h"
#include "hal/hal_common.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ============ 内部变量 ============ */
static bool         pwr_initialized = false;
static power_status_t pwr_status;

/* 库仑计累加器 */
static float coulomb_accumulator = 0;
static float battery_capacity_ah = 100.0f;  /* 电池容量 100Ah */

/* ============ 静态函数 ============ */
static float     adc_read_voltage(uint8_t channel);
static float     adc_read_current(uint8_t channel);

/* ============ 初始化 ============ */
hal_status_t power_init(void)
{
    if (pwr_initialized) return HAL_OK;

    printf("[PWR] 初始化电源管理系统...\n");

    /* 初始化ADC */
    // adc_init(PIN_PWR_BAT_ADC);

    /* 初始化控制引脚 */
    // gpio_set_mode(PIN_PWR_GEN_CTRL, GPIO_OUTPUT);
    // gpio_set_mode(PIN_PWR_MAIN_SW,  GPIO_OUTPUT);

    /* 重置库仑计 */
    coulomb_accumulator = 0;

    /* 读取初始状态 */
    pwr_status.source = POWER_SRC_UNKNOWN;
    pwr_status.voltage_v       = 48.0f;
    pwr_status.current_a       = 0;
    pwr_status.power_w         = 0;
    pwr_status.battery_soc_pct = 100;
    pwr_status.battery_temp_c  = 25.0f;
    pwr_status.charging        = false;
    pwr_status.runtime_hours   = 0;

    pwr_initialized = true;
    printf("[PWR] 电源管理初始化完成\n");
    return HAL_OK;
}

hal_status_t power_deinit(void)
{
    pwr_initialized = false;
    return HAL_OK;
}

/* ============ 获取电源状态 ============ */
hal_status_t power_get_status(power_status_t *status)
{
    if (!pwr_initialized) return HAL_NOT_INITIALIZED;
    if (!status) return HAL_INVALID_PARAM;

    /* 读取实时电压/电流 */
    pwr_status.voltage_v = adc_read_voltage(PIN_PWR_BAT_ADC);
    pwr_status.current_a = adc_read_current(PIN_PWR_BAT_ADC + 1);
    pwr_status.power_w   = pwr_status.voltage_v * pwr_status.current_a;

    /* 库仑计累加（每秒调用一次） */
    if (pwr_status.current_a > 0.1f) {
        coulomb_accumulator += pwr_status.current_a * 1.0f / 3600.0f;
    }

    /* 计算剩余电量 */
    float remaining_pct = ((battery_capacity_ah - coulomb_accumulator) / battery_capacity_ah) * 100.0f;
    if (remaining_pct < 0)   remaining_pct = 0;
    if (remaining_pct > 100) remaining_pct = 100;
    pwr_status.battery_soc_pct = (uint8_t)remaining_pct;

    memcpy(status, &pwr_status, sizeof(power_status_t));
    return HAL_OK;
}

/* ============ 切换电源来源 ============ */
hal_status_t power_switch_source(power_source_t source)
{
    if (!pwr_initialized) return HAL_NOT_INITIALIZED;

    switch (source) {
    case POWER_SRC_MAINS:
        /* 断开电池和发电机，切换到市电 */
        // gpio_write(PIN_PWR_GEN_CTRL, 0);
        // gpio_write(PIN_PWR_MAIN_SW, 1);
        printf("[PWR] 切换到市电供电\n");
        break;

    case POWER_SRC_GENERATOR:
        /* 启动发电机，切换负载 */
        power_generator_start();
        printf("[PWR] 切换到发电机供电\n");
        break;

    case POWER_SRC_BATTERY:
        /* 切换到电池 */
        // gpio_write(PIN_PWR_GEN_CTRL, 0);
        // gpio_write(PIN_PWR_MAIN_SW, 0);
        printf("[PWR] 切换到电池供电\n");
        break;

    default:
        return HAL_INVALID_PARAM;
    }

    pwr_status.source = source;
    return HAL_OK;
}

/* ============ 发电机控制 ============ */
hal_status_t power_generator_start(void)
{
    printf("[PWR] 启动发电机...\n");
    /* 启动信号保持 2 秒 */
    // gpio_write(PIN_PWR_GEN_CTRL, 1);
    // delay_ms(2000);
    /* 检测发电机输出电压是否稳定 */
    // if (adc_read_voltage(PIN_PWR_BAT_ADC) < 46.0f) {
    //     printf("[PWR] 发电机启动失败: 电压不稳定\n");
    //     gpio_write(PIN_PWR_GEN_CTRL, 0);
    //     return HAL_HARDWARE_FAULT;
    // }
    printf("[PWR] 发电机启动成功\n");
    return HAL_OK;
}

hal_status_t power_generator_stop(void)
{
    printf("[PWR] 停止发电机\n");
    // gpio_write(PIN_PWR_GEN_CTRL, 0);
    return HAL_OK;
}

/* ============ 读取电池电量（返回当前值） ============ */
uint8_t power_read_battery_soc(void)
{
    return pwr_status.battery_soc_pct;
}

/* ============ 读取总功耗 ============ */
float power_read_total_power(void)
{
    return pwr_status.voltage_v * pwr_status.current_a;
}

/* ============ 低电量检查 ============ */
bool power_check_battery_level(void)
{
    uint8_t soc = power_read_battery_soc();

    if (soc <= POWER_BAT_CRITICAL) {
        printf("[PWR] 严重低电: %d%%，请立即切换电源！\n", soc);
        return false;
    }
    if (soc <= POWER_BAT_LOW_WARN) {
        printf("[PWR] 低电量告警: %d%%\n", soc);
    }

    return soc > POWER_BAT_LOW_WARN;
}

/* ============ ADC 读取模拟 ============ */
static float adc_read_voltage(uint8_t channel)
{
#ifdef _WIN32
    /* 模拟：48V 基础 ±2V 波动 */
    return 48.0f + (rand() % 40 - 20) / 10.0f;
#else
    // uint16_t raw = adc_read(channel);
    // return (float)raw * 3.3f / 4096.0f * VOLTAGE_DIVIDER_RATIO;
    return 48.0f;
#endif
}

static float adc_read_current(uint8_t channel)
{
#ifdef _WIN32
    /* 模拟：轻载电流 0.5~2A */
    return 0.5f + (rand() % 15) / 10.0f;
#else
    return 1.0f;
#endif
}

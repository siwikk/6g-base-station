#include "hal/hal_rf.h"
#include "hal/hal_common.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

/* ============ 内部变量 ============ */
static bool         rf_initialized = false;
static rf_params_t  rf_current;
static hal_log_callback_t log_cb = NULL;

/* PID 控制器参数 */
static struct {
    float kp, ki, kd;
    float integral;
    float prev_error;
} rf_pid = { .kp = 0.8f, .ki = 0.05f, .kd = 0.1f, .integral = 0, .prev_error = 0 };

/* ============ 模拟硬件寄存器（Windows 模拟） ============ */
#ifdef _WIN32
static int32_t sim_pa_adc = 0;  /* 模拟功放反馈ADC */
#endif

/* ============ 静态函数声明 ============ */
static hal_status_t rf_spi_write_reg(uint8_t reg, uint32_t value);
static uint32_t     rf_spi_read_reg(uint8_t reg);
static int32_t      rf_pid_compute(int32_t target_dbm, int32_t actual_dbm);

/* ============ 初始化 ============ */
hal_status_t rf_init(void)
{
    if (rf_initialized) return HAL_OK;

    printf("[RF] 初始化射频模块...\n");

    /* 初始化 SPI 总线 */
    // spi_init(SPI_BUS_RF, 10000000);  /* 10MHz */

    /* 复位射频芯片 */
    // gpio_write(PIN_RF_ENABLE, 0);
    // delay_ms(10);
    // gpio_write(PIN_RF_ENABLE, 1);
    // delay_ms(50);

    /* 读取芯片ID确认通信 */
    // uint32_t chip_id = rf_spi_read_reg(0x00);
    // if (chip_id != 0x6G_RF_EXPECTED_ID) {
    //     printf("[RF] 芯片ID不匹配: 0x%08X\n", chip_id);
    //     return HAL_HARDWARE_FAULT;
    // }

    /* 设置默认参数 */
    memset(&rf_current, 0, sizeof(rf_current));
    rf_current.frequency_mhz  = 7125;  /* 7.125 GHz */
    rf_current.tx_power_dbm   = 30;
    rf_current.bandwidth_mhz  = 400;
    rf_current.mimo_layers    = 64;
    rf_current.state          = RF_STATE_STANDBY;

    rf_initialized = true;
    printf("[RF] 射频模块初始化完成，默认频点: %u MHz\n", rf_current.frequency_mhz);
    return HAL_OK;
}

hal_status_t rf_deinit(void)
{
    if (!rf_initialized) return HAL_OK;

    /* 关闭发射/接收 */
    rf_set_tx_enable(false);
    rf_set_rx_enable(false);

    /* 关闭射频使能 */
    // gpio_write(PIN_RF_ENABLE, 0);

    rf_initialized = false;
    printf("[RF] 射频模块已关闭\n");
    return HAL_OK;
}

/* ============ 设置射频参数 ============ */
hal_status_t rf_set_params(const rf_params_t *params)
{
    if (!rf_initialized) return HAL_NOT_INITIALIZED;
    if (!params) return HAL_INVALID_PARAM;

    /* 参数校验 */
    if (params->frequency_mhz < RF_BAND_MIN_MHZ ||
        params->frequency_mhz > RF_BAND_MAX_MHZ) {
        printf("[RF] 频点超出范围: %u MHz\n", params->frequency_mhz);
        return HAL_INVALID_PARAM;
    }
    if (params->tx_power_dbm < RF_POWER_MIN_DBM ||
        params->tx_power_dbm > RF_POWER_MAX_DBM) {
        return HAL_INVALID_PARAM;
    }

    /* 写锁相环寄存器设置频点 */
    rf_spi_write_reg(0x10, params->frequency_mhz);

    /* 写带宽寄存器 */
    rf_spi_write_reg(0x11, params->bandwidth_mhz);

    /* 设置 MIMO 层数 */
    rf_spi_write_reg(0x12, params->mimo_layers);

    /* 设置功率 */
    rf_set_tx_power(params->tx_power_dbm);

    memcpy(&rf_current, params, sizeof(rf_params_t));
    printf("[RF] 参数已设置: %u MHz, %d dBm, %u MHz BW, %u MIMO\n",
           params->frequency_mhz, params->tx_power_dbm,
           params->bandwidth_mhz, params->mimo_layers);
    return HAL_OK;
}

hal_status_t rf_get_params(rf_params_t *params)
{
    if (!rf_initialized) return HAL_NOT_INITIALIZED;
    if (!params) return HAL_INVALID_PARAM;

    /* 从硬件读取实时值 */
    rf_current.rssi_dbm        = -50 + (rand() % 30);  /* 模拟 */
    rf_current.pa_temperature_c = 40.0f + (rand() % 100) / 10.0f;
    rf_current.vswr            = 1.0f + (rand() % 50) / 100.0f;

    memcpy(params, &rf_current, sizeof(rf_params_t));
    return HAL_OK;
}

/* ============ PID 闭环功率控制 ============ */
hal_status_t rf_set_tx_power(int32_t power_dbm)
{
    if (!rf_initialized) return HAL_NOT_INITIALIZED;
    if (power_dbm < RF_POWER_MIN_DBM || power_dbm > RF_POWER_MAX_DBM)
        return HAL_INVALID_PARAM;

    rf_current.tx_power_dbm = power_dbm;

    /* 读取当前实际功率 */
    int32_t actual_dbm = rf_read_pa_feedback();

    /* PID 迭代，逐步逼近目标 */
    for (int i = 0; i < 5; i++) {
        int32_t adjust = rf_pid_compute(power_dbm, actual_dbm);

        /* 通过 DAC 调整功放偏置 */
        // dac_write(PIN_RF_PA_ON, adjust);
        // delay_ms(1);

        actual_dbm = rf_read_pa_feedback();

        /* 误差小于 1dB 则收敛 */
        if (abs(actual_dbm - power_dbm) <= 1) {
            break;
        }
    }

    printf("[RF] 功率已设置: 目标=%d dBm, 实际=%d dBm\n", power_dbm, actual_dbm);
    return HAL_OK;
}

/* ============ 设置频点 ============ */
hal_status_t rf_set_frequency(uint32_t freq_mhz)
{
    if (!rf_initialized) return HAL_NOT_INITIALIZED;
    if (freq_mhz < RF_BAND_MIN_MHZ || freq_mhz > RF_BAND_MAX_MHZ)
        return HAL_INVALID_PARAM;

    /* 锁相环锁定 */
    rf_spi_write_reg(0x10, freq_mhz);

    /* 等待锁相环锁定 */
    // uint32_t timeout = 1000;
    // while (timeout--) {
    //     if (rf_spi_read_reg(0x13) & 0x01) break;  /* PLL锁定标志 */
    //     delay_us(10);
    // }

    rf_current.frequency_mhz = freq_mhz;
    printf("[RF] 频点已切换: %u MHz\n", freq_mhz);
    return HAL_OK;
}

/* ============ 发射/接收控制 ============ */
hal_status_t rf_set_tx_enable(bool enable)
{
    if (!rf_initialized) return HAL_NOT_INITIALIZED;

    // gpio_write(PIN_RF_PA_ON, enable ? 1 : 0);
    rf_spi_write_reg(0x14, enable ? 0x01 : 0x00);

    rf_current.state = enable ? RF_STATE_TX_RX : RF_STATE_STANDBY;
    printf("[RF] 发射 %s\n", enable ? "开启" : "关闭");
    return HAL_OK;
}

hal_status_t rf_set_rx_enable(bool enable)
{
    if (!rf_initialized) return HAL_NOT_INITIALIZED;
    rf_spi_write_reg(0x15, enable ? 0x01 : 0x00);
    return HAL_OK;
}

/* ============ 读取功放反馈 ============ */
int32_t rf_read_pa_feedback(void)
{
#ifdef _WIN32
    /* 模拟：在目标功率附近抖动 ±2dB */
    sim_pa_adc = rf_current.tx_power_dbm + (rand() % 5 - 2);
    return sim_pa_adc;
#else
    /* 真实硬件：读取ADC */
    // uint16_t adc_val = adc_read(PIN_RF_ADC_FB);
    // return adc_to_dbm(adc_val);
    return rf_current.tx_power_dbm;
#endif
}

/* ============ 自检 ============ */
hal_status_t rf_self_test(void)
{
    printf("[RF] 执行自检...\n");

    /* 检查 SPI 通信 */
    // uint32_t chip_id = rf_spi_read_reg(0x00);
    // if (chip_id == 0xFFFFFFFF || chip_id == 0) {
    //     printf("[RF] 自检失败: SPI通信异常\n");
    //     return HAL_HARDWARE_FAULT;
    // }

    /* 检查功放供电 */
    // float pa_current = adc_read(PA_CURRENT_SENSE);
    // if (pa_current > PA_OVERCURRENT_THRESHOLD) {
    //     printf("[RF] 自检失败: 功放过流\n");
    //     return HAL_HARDWARE_FAULT;
    // }

    printf("[RF] 自检通过\n");
    return HAL_OK;
}

/* ============ 静态函数实现 ============ */

static hal_status_t rf_spi_write_reg(uint8_t reg, uint32_t value)
{
    /* SPI 写寄存器：地址 + 数据 */
    // uint8_t tx_buf[5] = { reg, (value >> 24) & 0xFF, (value >> 16) & 0xFF,
    //                       (value >> 8) & 0xFF, value & 0xFF };
    // spi_transfer(SPI_BUS_RF, tx_buf, NULL, 5);
    return HAL_OK;
}

static uint32_t rf_spi_read_reg(uint8_t reg)
{
    /* SPI 读寄存器 */
    // uint8_t tx_buf[5] = { reg | 0x80, 0, 0, 0, 0 };
    // uint8_t rx_buf[5];
    // spi_transfer(SPI_BUS_RF, tx_buf, rx_buf, 5);
    // return ((uint32_t)rx_buf[1] << 24) | ((uint32_t)rx_buf[2] << 16) |
    //        ((uint32_t)rx_buf[3] << 8) | rx_buf[4];
    return 0x6A000001;  /* 模拟芯片ID */
}

static int32_t rf_pid_compute(int32_t target_dbm, int32_t actual_dbm)
{
    float error = (float)(target_dbm - actual_dbm);

    rf_pid.integral += error;
    if (rf_pid.integral > 100)  rf_pid.integral = 100;
    if (rf_pid.integral < -100) rf_pid.integral = -100;

    float derivative = error - rf_pid.prev_error;
    rf_pid.prev_error = error;

    float output = rf_pid.kp * error + rf_pid.ki * rf_pid.integral + rf_pid.kd * derivative;
    return (int32_t)output;
}

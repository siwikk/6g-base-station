#ifndef HAL_RF_H
#define HAL_RF_H

#include "hal/hal_common.h"

/* ============ 6G频段定义 ============ */
#define RF_BAND_MIN_MHZ     7000   /* 7.0 GHz */
#define RF_BAND_MAX_MHZ     8000   /* 8.0 GHz */
#define RF_POWER_MIN_DBM    20
#define RF_POWER_MAX_DBM    46
#define RF_BANDWIDTH_MIN_MHZ 100
#define RF_BANDWIDTH_MAX_MHZ 800

/* ============ 射频状态 ============ */
typedef enum {
    RF_STATE_OFF,
    RF_STATE_STANDBY,
    RF_STATE_TX_ONLY,
    RF_STATE_RX_ONLY,
    RF_STATE_TX_RX,
    RF_STATE_FAULT
} rf_state_t;

/* ============ 射频参数 ============ */
typedef struct {
    uint32_t    frequency_mhz;      /* 中心频点 (MHz) */
    int32_t     tx_power_dbm;       /* 发射功率 (dBm) */
    uint32_t    bandwidth_mhz;      /* 带宽 (MHz) */
    uint32_t    mimo_layers;        /* MIMO 层数 */
    rf_state_t  state;              /* 当前状态 */
    float       pa_temperature_c;   /* 功放温度 (°C) */
    float       vswr;               /* 驻波比 */
    int32_t     rssi_dbm;           /* 接收信号强度 (dBm) */
} rf_params_t;

/* ============ API ============ */

/**
 * @brief 初始化射频模块
 * @return HAL_OK 成功，其他 失败
 */
hal_status_t rf_init(void);

/**
 * @brief 去初始化射频模块
 */
hal_status_t rf_deinit(void);

/**
 * @brief 设置射频参数
 * @param params 射频参数
 */
hal_status_t rf_set_params(const rf_params_t *params);

/**
 * @brief 获取当前射频参数
 * @param params 输出参数
 */
hal_status_t rf_get_params(rf_params_t *params);

/**
 * @brief 设置发射功率（PID闭环控制）
 * @param power_dbm 目标功率 (dBm)
 */
hal_status_t rf_set_tx_power(int32_t power_dbm);

/**
 * @brief 设置中心频点
 * @param freq_mhz 频点 (MHz)
 */
hal_status_t rf_set_frequency(uint32_t freq_mhz);

/**
 * @brief 开启/关闭射频发射
 * @param enable true=开启 false=关闭
 */
hal_status_t rf_set_tx_enable(bool enable);

/**
 * @brief 开启/关闭射频接收
 */
hal_status_t rf_set_rx_enable(bool enable);

/**
 * @brief 读取功放反馈ADC值，计算实际输出功率
 * @return 实际输出功率 (dBm)
 */
int32_t rf_read_pa_feedback(void);

/**
 * @brief 射频自检
 */
hal_status_t rf_self_test(void);

#endif /* HAL_RF_H */

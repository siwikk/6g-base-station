/**
 * @file doppler_compensation.h
 * @brief 移动场景优化 — 多普勒频移补偿与基站预切换
 *
 * 算法：
 *   - 多普勒频移计算: f_d = v * cos(θ) / λ
 *   - 频率补偿: 调整本地振荡器频率
 *   - 基站预切换: 预测切换时机，提前建立连接
 *
 * 流程：GPS获取车速/方向 → 计算多普勒频偏 → 调整本地振荡器频率补偿 →
 *        监测邻基站信号强度 → 预测切换时机 → 提前建立连接 → 无缝切换
 */

#ifndef DOPPLER_COMPENSATION_H
#define DOPPLER_COMPENSATION_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========== 常量定义 ========== */

/** 光速 (m/s) */
#define SPEED_OF_LIGHT 299792458.0

/* ========== 数据结构 ========== */

/** 运动向量 */
typedef struct {
    float speed_ms;        /**< 速度 (m/s) */
    float heading_deg;     /**< 航向角 (度, 0=北) */
    float latitude;        /**< 纬度 */
    float longitude;       /**< 经度 */
    float altitude_m;      /**< 海拔 (m) */
} motion_vector_t;

/** 邻基站信息 */
typedef struct {
    char   station_id[32]; /**< 基站ID */
    float  latitude;
    float  longitude;
    float  signal_strength_dbm;  /**< 信号强度 (dBm) */
    float  distance_km;          /**< 距离 (km) */
    float  frequency_hz;         /**< 载波频率 (Hz) */
    bool   is_target;            /**< 是否为切换目标 */
} neighbor_station_t;

/** 多普勒补偿结果 */
typedef struct {
    float doppler_shift_hz;       /**< 多普勒频移 (Hz) */
    float compensation_ppm;       /**< 频率补偿量 (PPM) */
    float relative_velocity_ms;   /**< 相对速度 (m/s) */
    float cos_theta;              /**< cos(θ) 方向余弦 */
    bool  compensation_active;    /**< 补偿是否激活 */
} doppler_result_t;

/** 切换预测结果 */
typedef struct {
    bool   handover_needed;       /**< 是否需要切换 */
    char   target_station_id[32]; /**< 目标基站ID */
    float  estimated_time_s;      /**< 预计切换时间 (秒) */
    float  confidence;            /**< 置信度 (0-1) */
    float  current_rsrp_dbm;      /**< 当前RSRP */
    float  target_rsrp_dbm;       /**< 目标RSRP */
} handover_prediction_t;

/* ========== 回调类型 ========== */

typedef void (*handover_callback_t)(const handover_prediction_t *prediction);

/* ========== API 函数声明 ========== */

/**
 * @brief 初始化多普勒补偿模块
 * @param carrier_freq_hz 载波频率 (Hz, 如 7.125e9 = 7.125GHz)
 * @param callback        切换预测回调
 * @return 0=成功
 */
int doppler_init(double carrier_freq_hz, handover_callback_t callback);

/**
 * @brief 更新运动向量 (由GPS模块周期性调用)
 * @param motion 当前运动向量
 * @return 0=成功
 */
int doppler_update_motion(const motion_vector_t *motion);

/**
 * @brief 更新邻基站信息
 * @param neighbors 邻基站数组
 * @param count     数组长度
 * @return 0=成功
 */
int doppler_update_neighbors(const neighbor_station_t *neighbors, int count);

/**
 * @brief 计算当前多普勒频移
 * @param result 输出参数
 * @return 0=成功
 */
int doppler_calculate(doppler_result_t *result);

/**
 * @brief 获取频率补偿值 (PPM)
 * @return 补偿值(ppm)，0表示无需补偿
 */
float doppler_get_compensation_ppm(void);

/**
 * @brief 预测基站切换
 * @param prediction 输出参数
 * @return 0=成功
 */
int doppler_predict_handover(handover_prediction_t *prediction);

/**
 * @brief 执行频率补偿 (写入本地振荡器)
 * @param ppm 补偿值(ppm)
 * @return 0=成功
 */
int doppler_apply_compensation(float ppm);

/**
 * @brief 禁用/启用多普勒补偿
 * @param enable true=启用, false=禁用
 */
void doppler_set_enabled(bool enable);

#ifdef __cplusplus
}
#endif

#endif /* DOPPLER_COMPENSATION_H */

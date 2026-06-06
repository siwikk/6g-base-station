/**
 * @file doppler_compensation.c
 * @brief 移动场景优化 — 多普勒频移补偿实现
 *
 * 多普勒频移公式: f_d = (v * cos(θ)) / c * f_c
 *   其中 v = 相对速度, θ = 运动方向与信号到达方向夹角
 *   c = 光速, f_c = 载波频率
 */

#include "hal_doppler.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ========== 常量 ========== */

#define MAX_NEIGHBORS       32
#define HANDOVER_HYSTERESIS_DB 3.0f  /**< 切换迟滞 (dB) */
#define MIN_HANDOVER_INTERVAL_S 2.0f /**< 最小切换间隔 (秒) */

/* ========== 模块内部状态 ========== */

static struct {
    bool initialized;
    bool enabled;
    double carrier_freq_hz;               /**< 载波频率 (Hz) */
    motion_vector_t current_motion;        /**< 当前运动状态 */
    neighbor_station_t neighbors[MAX_NEIGHBORS]; /**< 邻基站列表 */
    int neighbor_count;
    doppler_result_t last_result;          /**< 最近一次计算结果 */
    handover_prediction_t last_prediction; /**< 最近一次切换预测 */
    handover_callback_t callback;
    double last_handover_time_s;           /**< 上次切换时间 */
    char current_station_id[32];           /**< 当前连接基站 */
} g_doppler = {0};

/* ========== 内部函数 ========== */

/** 计算两点间距离 (Haversine简化，短距离可用平面近似) */
static float calc_distance_km(float lat1, float lon1, float lat2, float lon2) {
    float dlat = (lat2 - lat1) * 111.32f; /* 1°纬度 ≈ 111.32 km */
    float dlon = (lon2 - lon1) * 111.32f * cosf((lat1 + lat2) * 0.5f * 0.0174533f);
    return sqrtf(dlat * dlat + dlon * dlon);
}

/** 计算方位角 (度) */
static float calc_bearing_deg(float lat1, float lon1, float lat2, float lon2) {
    float dlon = (lon2 - lon1) * 0.0174533f;
    float y = sinf(dlon) * cosf(lat2 * 0.0174533f);
    float x = cosf(lat1 * 0.0174533f) * sinf(lat2 * 0.0174533f) -
              sinf(lat1 * 0.0174533f) * cosf(lat2 * 0.0174533f) * cosf(dlon);
    float bearing = atan2f(y, x) * 57.29578f; /* 弧度转度 */
    return fmodf(bearing + 360.0f, 360.0f);
}

/* ========== API 实现 ========== */

int doppler_init(double carrier_freq_hz, handover_callback_t callback) {
    memset(&g_doppler, 0, sizeof(g_doppler));
    g_doppler.carrier_freq_hz = carrier_freq_hz;
    g_doppler.callback = callback;
    g_doppler.enabled = true;
    g_doppler.initialized = true;
    printf("[Doppler] 初始化完成, fc=%.3f GHz\n", carrier_freq_hz / 1e9);
    return 0;
}

int doppler_update_motion(const motion_vector_t *motion) {
    if (!g_doppler.initialized || !motion) return -1;
    memcpy(&g_doppler.current_motion, motion, sizeof(motion_vector_t));
    return 0;
}

int doppler_update_neighbors(const neighbor_station_t *neighbors, int count) {
    if (!g_doppler.initialized || !neighbors || count < 0) return -1;
    int n = (count > MAX_NEIGHBORS) ? MAX_NEIGHBORS : count;
    memcpy(g_doppler.neighbors, neighbors, n * sizeof(neighbor_station_t));
    g_doppler.neighbor_count = n;

    /* 更新距离信息 */
    for (int i = 0; i < n; i++) {
        g_doppler.neighbors[i].distance_km = calc_distance_km(
            g_doppler.current_motion.latitude, g_doppler.current_motion.longitude,
            g_doppler.neighbors[i].latitude, g_doppler.neighbors[i].longitude);
    }
    return 0;
}

int doppler_calculate(doppler_result_t *result) {
    if (!g_doppler.initialized || !result) return -1;

    memset(result, 0, sizeof(doppler_result_t));

    if (!g_doppler.enabled || g_doppler.current_motion.speed_ms < 0.5f) {
        return 0; /* 静止或低速，无需补偿 */
    }

    /* 查找当前连接的基站（信号最强的） */
    neighbor_station_t *serving = NULL;
    float max_rssi = -999.0f;
    for (int i = 0; i < g_doppler.neighbor_count; i++) {
        if (g_doppler.neighbors[i].signal_strength_dbm > max_rssi) {
            max_rssi = g_doppler.neighbors[i].signal_strength_dbm;
            serving = &g_doppler.neighbors[i];
        }
    }

    if (!serving) return -1;

    /* 计算相对速度方向与信号到达方向的夹角 */
    float bearing_to_bs = calc_bearing_deg(
        g_doppler.current_motion.latitude, g_doppler.current_motion.longitude,
        serving->latitude, serving->longitude);

    /* cos(θ): 运动方向与基站方向的夹角余弦 */
    float heading_rad = g_doppler.current_motion.heading_deg * 0.0174533f;
    float bearing_rad = bearing_to_bs * 0.0174533f;
    float cos_theta = cosf(heading_rad - bearing_rad);

    /* 相对速度: v_r = v * cos(θ) (正值=靠近基站, 负值=远离基站) */
    float relative_velocity = g_doppler.current_motion.speed_ms * cos_theta;

    /* 多普勒频移: f_d = v_r / c * f_c */
    double doppler_shift = (relative_velocity / SPEED_OF_LIGHT) * g_doppler.carrier_freq_hz;

    /* 频率补偿量 (PPM) */
    double compensation_ppm = -(doppler_shift / g_doppler.carrier_freq_hz) * 1e6;

    result->doppler_shift_hz = (float)doppler_shift;
    result->compensation_ppm = (float)compensation_ppm;
    result->relative_velocity_ms = relative_velocity;
    result->cos_theta = cos_theta;
    result->compensation_active = (fabsf((float)doppler_shift) > 10.0f); /* >10Hz才激活 */

    memcpy(&g_doppler.last_result, result, sizeof(doppler_result_t));
    return 0;
}

float doppler_get_compensation_ppm(void) {
    doppler_result_t result;
    if (doppler_calculate(&result) == 0 && result.compensation_active) {
        return result.compensation_ppm;
    }
    return 0.0f;
}

int doppler_apply_compensation(float ppm) {
    if (!g_doppler.initialized) return -1;

    /* 实际硬件操作: 通过SPI/I2C写入TCXO/VCXO的DAC调节电压 */
    /* 此处为模拟实现 */
    printf("[Doppler] 频率补偿: %.2f PPM (%.2f Hz @ %.3f GHz)\n",
           ppm,
           ppm * 1e-6 * g_doppler.carrier_freq_hz,
           g_doppler.carrier_freq_hz / 1e9);
    return 0;
}

int doppler_predict_handover(handover_prediction_t *prediction) {
    if (!g_doppler.initialized || !prediction) return -1;

    memset(prediction, 0, sizeof(handover_prediction_t));

    if (g_doppler.neighbor_count < 2) return 0;

    /* 找到当前服务基站和目标基站 */
    neighbor_station_t *serving = NULL;
    neighbor_station_t *best_target = NULL;
    float max_rssi = -999.0f;
    float second_rssi = -999.0f;

    for (int i = 0; i < g_doppler.neighbor_count; i++) {
        float rssi = g_doppler.neighbors[i].signal_strength_dbm;
        if (rssi > max_rssi) {
            second_rssi = max_rssi;
            best_target = serving;
            max_rssi = rssi;
            serving = &g_doppler.neighbors[i];
        } else if (rssi > second_rssi) {
            second_rssi = rssi;
            best_target = &g_doppler.neighbors[i];
        }
    }

    if (!serving || !best_target) return 0;

    prediction->current_rsrp_dbm = serving->signal_strength_dbm;
    prediction->target_rsrp_dbm = best_target->signal_strength_dbm;

    /* 切换条件: 目标信号强度 > 当前信号强度 + 迟滞值 */
    float delta = prediction->target_rsrp_dbm - prediction->current_rsrp_dbm;

    if (delta > HANDOVER_HYSTERESIS_DB) {
        prediction->handover_needed = true;
        strncpy(prediction->target_station_id, best_target->station_id,
                sizeof(prediction->target_station_id) - 1);
    }

    /* 估算切换时间: 基于相对速度和距离变化率 */
    if (prediction->handover_needed && g_doppler.current_motion.speed_ms > 0.5f) {
        float d1 = serving->distance_km;
        float d2 = best_target->distance_km;
        float closing_speed = g_doppler.current_motion.speed_ms;
        prediction->estimated_time_s = (d1 * 1000.0f) / closing_speed * 0.5f;
        prediction->confidence = (delta > 6.0f) ? 0.9f : 0.6f;
    } else {
        prediction->confidence = 0.0f;
        prediction->estimated_time_s = 999.0f;
    }

    memcpy(&g_doppler.last_prediction, prediction, sizeof(handover_prediction_t));

    /* 触发回调 */
    if (prediction->handover_needed && g_doppler.callback) {
        g_doppler.callback(prediction);
    }

    return 0;
}

void doppler_set_enabled(bool enable) {
    g_doppler.enabled = enable;
    printf("[Doppler] 补偿%s\n", enable ? "启用" : "禁用");
}

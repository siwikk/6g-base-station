#ifndef HAL_GPS_H
#define HAL_GPS_H

#include "hal/hal_common.h"

/* ============ GPS 定位状态 ============ */
typedef enum {
    GPS_FIX_NONE,
    GPS_FIX_2D,
    GPS_FIX_3D,
    GPS_FIX_DGPS
} gps_fix_t;

/* ============ GPS 数据 ============ */
typedef struct {
    double      latitude;           /* 纬度 (度) */
    double      longitude;          /* 经度 (度) */
    float       altitude_m;         /* 海拔 (米) */
    float       speed_kmh;          /* 地面速度 (km/h) */
    float       course_deg;         /* 航向角 (度) */
    uint8_t     satellites_used;    /* 使用卫星数 */
    gps_fix_t   fix_type;           /* 定位类型 */
    float       hdop;               /* 水平精度因子 */
    uint16_t    year;               /* UTC 年 */
    uint8_t     month;              /* UTC 月 */
    uint8_t     day;                /* UTC 日 */
    uint8_t     hour;               /* UTC 时 */
    uint8_t     minute;             /* UTC 分 */
    uint8_t     second;             /* UTC 秒 */
} gps_data_t;

/* ============ NMEA 解析缓冲区 ============ */
#define NMEA_BUFFER_SIZE  256
#define NMEA_MAX_FIELDS   20

/* ============ API ============ */
hal_status_t gps_init(void);
hal_status_t gps_deinit(void);

/**
 * @brief 解析 UART 接收到的 NMEA 数据
 * @param byte 从 UART 接收的单个字节
 */
void gps_feed_byte(uint8_t byte);

/**
 * @brief 获取最新 GPS 数据
 * @param data 输出数据
 */
hal_status_t gps_get_data(gps_data_t *data);

/**
 * @brief 检查 GPS 数据是否有效（3D fix 且 HDOP < 5.0）
 * @return true=有效 false=无效
 */
bool gps_data_is_valid(const gps_data_t *data);

/**
 * @brief 计算与参考点的距离和方位
 * @param lat1, lon1 参考点经纬度 (度)
 * @param lat2, lon2 目标点经纬度 (度)
 * @param distance_m 输出距离 (米)
 * @param bearing_deg 输出方位角 (度)
 */
void gps_calc_distance_bearing(double lat1, double lon1,
                                double lat2, double lon2,
                                float *distance_m, float *bearing_deg);

#endif /* HAL_GPS_H */

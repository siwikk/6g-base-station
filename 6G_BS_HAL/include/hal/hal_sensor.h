#ifndef HAL_SENSOR_H
#define HAL_SENSOR_H

#include "hal/hal_common.h"

/* ============ 传感器类型 ============ */
typedef enum {
    SENSOR_TEMP_HUM,        /* 温湿度 */
    SENSOR_IMU,             /* 惯性测量 (加速度+陀螺仪) */
    SENSOR_VIBRATION,       /* 振动 */
    SENSOR_COUNT
} sensor_type_t;

/* ============ 温湿度数据 ============ */
typedef struct {
    float temperature_c;    /* 温度 (°C) */
    float humidity_pct;     /* 相对湿度 (%) */
} temp_hum_data_t;

/* ============ IMU 数据 ============ */
typedef struct {
    float accel_x;          /* 加速度 X (g) */
    float accel_y;          /* 加速度 Y (g) */
    float accel_z;          /* 加速度 Z (g) */
    float gyro_x;           /* 角速度 X (°/s) */
    float gyro_y;           /* 角速度 Y (°/s) */
    float gyro_z;           /* 角速度 Z (°/s) */
    float roll;             /* 横滚角 (度) */
    float pitch;            /* 俯仰角 (度) */
    float yaw;              /* 偏航角 (度) */
} imu_data_t;

/* ============ 振动数据 ============ */
typedef struct {
    float   frequency_hz;   /* 主振频率 (Hz) */
    float   amplitude_g;    /* 振幅 (g) */
    float   rms_g;          /* 均方根值 (g) */
} vibration_data_t;

/* ============ 滑动滤波器 ============ */
#define FILTER_WINDOW_SIZE 8

typedef struct {
    float buffer[FILTER_WINDOW_SIZE];
    uint8_t index;
    uint8_t count;
} sliding_avg_filter_t;

/* ============ API ============ */
hal_status_t sensor_init(void);
hal_status_t sensor_deinit(void);

/**
 * @brief 读取温湿度
 */
hal_status_t sensor_read_temp_hum(temp_hum_data_t *data);

/**
 * @brief 读取 IMU 数据
 */
hal_status_t sensor_read_imu(imu_data_t *data);

/**
 * @brief 读取振动数据
 */
hal_status_t sensor_read_vibration(vibration_data_t *data);

/**
 * @brief 读取所有传感器（批量读取）
 */
hal_status_t sensor_read_all(temp_hum_data_t *th, imu_data_t *imu, vibration_data_t *vib);

/* ============ 滑动平均滤波器 ============ */

/**
 * @brief 初始化滤波器
 */
void filter_init(sliding_avg_filter_t *f);

/**
 * @brief 输入新值，返回滤波结果
 */
float filter_update(sliding_avg_filter_t *f, float value);

#endif /* HAL_SENSOR_H */

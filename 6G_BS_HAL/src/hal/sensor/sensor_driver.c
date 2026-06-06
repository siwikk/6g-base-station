#include "hal/hal_sensor.h"
#include "hal/hal_common.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============ 内部变量 ============ */
static bool sensor_initialized = false;

/* 滑动滤波器实例 */
static sliding_avg_filter_t filter_temp;
static sliding_avg_filter_t filter_hum;
static sliding_avg_filter_t filter_vib_rms;

/* ============ 静态函数 ============ */
static hal_status_t i2c_read(uint8_t dev_addr, uint8_t reg, uint8_t *data, uint16_t len);
static hal_status_t i2c_write(uint8_t dev_addr, uint8_t reg, uint8_t data);

/* ============ 初始化 ============ */
hal_status_t sensor_init(void)
{
    if (sensor_initialized) return HAL_OK;

    printf("[SENSOR] 初始化传感器...\n");

    /* 初始化 I2C 总线 */
    // i2c_init(I2C_BUS_SENSOR, 400000);  /* 400kHz */

    /* 检查温湿度传感器 */
    // uint8_t whoami = 0;
    // i2c_read(I2C_ADDR_TEMP_HUM, 0x0F, &whoami, 1);
    // if (whoami != 0x44) {
    //     printf("[SENSOR] 温湿度传感器未响应\n");
    // }

    /* 检查 IMU */
    // i2c_read(I2C_ADDR_IMU, 0x00, &whoami, 1);
    // if (whoami != 0x68) {
    //     printf("[SENSOR] IMU 未响应\n");
    // }

    /* 初始化滤波器 */
    filter_init(&filter_temp);
    filter_init(&filter_hum);
    filter_init(&filter_vib_rms);

    sensor_initialized = true;
    printf("[SENSOR] 传感器初始化完成\n");
    return HAL_OK;
}

hal_status_t sensor_deinit(void)
{
    sensor_initialized = false;
    return HAL_OK;
}

/* ============ 读取温湿度 ============ */
hal_status_t sensor_read_temp_hum(temp_hum_data_t *data)
{
    if (!sensor_initialized) return HAL_NOT_INITIALIZED;
    if (!data) return HAL_INVALID_PARAM;

#ifdef _WIN32
    /* 模拟数据：25-35°C, 40-70%RH */
    float raw_temp = 30.0f + (rand() % 100) / 10.0f;
    float raw_hum  = 55.0f + (rand() % 200) / 10.0f;
#else
    /* 真实硬件：触发温湿度传感器测量 */
    uint8_t cmd[] = {0x2C, 0x06};  /* 触发测量命令 */
    i2c_write(I2C_ADDR_TEMP_HUM, cmd[0], cmd[1]);

    // delay_ms(15);  /* 等待测量完成 */

    /* 读取6字节数据 */
    uint8_t raw[6];
    i2c_read(I2C_ADDR_TEMP_HUM, 0x00, raw, 6);

    /* SHT4x 协议转换 */
    uint16_t temp_raw = ((uint16_t)raw[0] << 8) | raw[1];
    uint16_t hum_raw  = ((uint16_t)raw[3] << 8) | raw[4];

    float raw_temp = -45.0f + 175.0f * (float)temp_raw / 65535.0f;
    float raw_hum  = -6.0f  + 125.0f * (float)hum_raw  / 65535.0f;
    if (raw_hum > 100) raw_hum = 100;
    if (raw_hum < 0)   raw_hum = 0;
#endif

    /* 滑动平均滤波 */
    data->temperature_c = filter_update(&filter_temp, raw_temp);
    data->humidity_pct  = filter_update(&filter_hum, raw_hum);

    return HAL_OK;
}

/* ============ 读取 IMU ============ */
hal_status_t sensor_read_imu(imu_data_t *data)
{
    if (!sensor_initialized) return HAL_NOT_INITIALIZED;
    if (!data) return HAL_INVALID_PARAM;

#ifdef _WIN32
    /* 模拟数据 */
    data->accel_x = 0.01f + (rand() % 20 - 10) / 1000.0f;
    data->accel_y = 0.02f + (rand() % 20 - 10) / 1000.0f;
    data->accel_z = 0.98f + (rand() % 20 - 10) / 1000.0f;
    data->gyro_x  = (rand() % 20 - 10) / 10.0f;
    data->gyro_y  = (rand() % 20 - 10) / 10.0f;
    data->gyro_z  = (rand() % 20 - 10) / 10.0f;
#else
    /* 读取 IMU 原始数据 */
    uint8_t raw[14];
    i2c_read(I2C_ADDR_IMU, 0x3B, raw, 14);

    /* MPU6050/ICM-20948 协议转换 */
    int16_t ax = ((int16_t)raw[0] << 8) | raw[1];
    int16_t ay = ((int16_t)raw[2] << 8) | raw[3];
    int16_t az = ((int16_t)raw[4] << 8) | raw[5];
    int16_t gx = ((int16_t)raw[8] << 8) | raw[9];
    int16_t gy = ((int16_t)raw[10] << 8) | raw[11];
    int16_t gz = ((int16_t)raw[12] << 8) | raw[13];

    data->accel_x = (float)ax / 16384.0f;  /* ±2g 量程 */
    data->accel_y = (float)ay / 16384.0f;
    data->accel_z = (float)az / 16384.0f;
    data->gyro_x  = (float)gx / 131.0f;    /* ±250°/s 量程 */
    data->gyro_y  = (float)gy / 131.0f;
    data->gyro_z  = (float)gz / 131.0f;
#endif

    /* 从加速度计计算倾角 */
    float accel_norm = sqrt(data->accel_x * data->accel_x +
                            data->accel_y * data->accel_y +
                            data->accel_z * data->accel_z);
    if (accel_norm > 0.001f) {
        data->roll  = atan2(data->accel_y, data->accel_z) * 180.0f / M_PI;
        data->pitch = atan2(-data->accel_x,
                            sqrt(data->accel_y * data->accel_y +
                                 data->accel_z * data->accel_z)) * 180.0f / M_PI;
    }

    return HAL_OK;
}

/* ============ 读取振动 ============ */
hal_status_t sensor_read_vibration(vibration_data_t *data)
{
    if (!sensor_initialized) return HAL_NOT_INITIALIZED;
    if (!data) return HAL_INVALID_PARAM;

#ifdef _WIN32
    float raw_rms = 0.5f + (rand() % 100) / 100.0f;
#else
    /* 读取振动传感器 */
    uint8_t raw[2];
    i2c_read(I2C_ADDR_VIB, 0x03, raw, 2);
    int16_t vib_raw = ((int16_t)raw[0] << 8) | raw[1];
    float raw_rms = (float)vib_raw / 100.0f;
#endif

    data->rms_g = filter_update(&filter_vib_rms, raw_rms);
    data->amplitude_g   = data->rms_g * 1.414f;
    data->frequency_hz  = 50.0f;  /* 固定值，实际需FFT计算 */

    return HAL_OK;
}

/* ============ 批量读取所有传感器 ============ */
hal_status_t sensor_read_all(temp_hum_data_t *th, imu_data_t *imu, vibration_data_t *vib)
{
    hal_status_t ret = HAL_OK;

    if (th)  ret |= sensor_read_temp_hum(th);
    if (imu) ret |= sensor_read_imu(imu);
    if (vib) ret |= sensor_read_vibration(vib);

    return ret;
}

/* ============ 滑动平均滤波器 ============ */
void filter_init(sliding_avg_filter_t *f)
{
    f->index = 0;
    f->count = 0;
    memset(f->buffer, 0, sizeof(f->buffer));
}

float filter_update(sliding_avg_filter_t *f, float value)
{
    f->buffer[f->index] = value;
    f->index = (f->index + 1) % FILTER_WINDOW_SIZE;
    if (f->count < FILTER_WINDOW_SIZE) f->count++;

    /* 计算平均值 */
    float sum = 0;
    for (uint8_t i = 0; i < f->count; i++) {
        sum += f->buffer[i];
    }
    return sum / (float)f->count;
}

/* ============ I2C 读写模拟 ============ */
static hal_status_t i2c_read(uint8_t dev_addr, uint8_t reg, uint8_t *data, uint16_t len)
{
    /* i2c_start(dev_addr << 1 | I2C_WRITE);
     * i2c_write_byte(reg);
     * i2c_restart(dev_addr << 1 | I2C_READ);
     * for (uint16_t i = 0; i < len; i++) {
     *     data[i] = i2c_read_byte(i == len - 1 ? I2C_NACK : I2C_ACK);
     * }
     * i2c_stop(); */
    return HAL_OK;
}

static hal_status_t i2c_write(uint8_t dev_addr, uint8_t reg, uint8_t data)
{
    /* i2c_start(dev_addr << 1 | I2C_WRITE);
     * i2c_write_byte(reg);
     * i2c_write_byte(data);
     * i2c_stop(); */
    return HAL_OK;
}

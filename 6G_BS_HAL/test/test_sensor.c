#include "hal/hal_sensor.h"
#include <stdio.h>

extern int total_tests, passed_tests;
#define ASSERT(cond, msg) do { total_tests++; if (!(cond)) printf("  [FAIL] %s\n", msg); else { printf("  [PASS] %s\n", msg); passed_tests++; } } while(0)

void test_sensor_all(void)
{
    printf("--- 传感器模块测试 ---\n");

    temp_hum_data_t   th;
    imu_data_t        imu;
    vibration_data_t  vib;

    ASSERT(sensor_init() == HAL_OK, "传感器初始化");

    /* 温湿度 */
    ASSERT(sensor_read_temp_hum(&th) == HAL_OK, "读取温湿度");
    ASSERT(th.temperature_c > -10 && th.temperature_c < 60, "温度范围合理");
    ASSERT(th.humidity_pct >= 0 && th.humidity_pct <= 100, "湿度范围合理");

    /* IMU */
    ASSERT(sensor_read_imu(&imu) == HAL_OK, "读取IMU");
    ASSERT(imu.accel_z > 0.5f && imu.accel_z < 1.5f, "Z轴加速度≈1g");
    ASSERT(imu.roll >= -90 && imu.roll <= 90, "横滚角范围合理");
    ASSERT(imu.pitch >= -90 && imu.pitch <= 90, "俯仰角范围合理");

    /* 振动 */
    ASSERT(sensor_read_vibration(&vib) == HAL_OK, "读取振动");
    ASSERT(vib.rms_g >= 0, "振动RMS非负");

    /* 批量读取 */
    ASSERT(sensor_read_all(&th, &imu, &vib) == HAL_OK, "批量读取所有传感器");

    /* 滑动滤波器 */
    sliding_avg_filter_t filter;
    filter_init(&filter);

    float sum = 0;
    for (int i = 0; i < 100; i++) {
        sum = filter_update(&filter, (float)i);
    }
    ASSERT(sum > 90 && sum < 100, "滑动平均滤波正确");

    sensor_deinit();
    printf("\n");
}

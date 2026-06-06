#include "hal/hal_gps.h"
#include <stdio.h>
#include <string.h>

extern int total_tests, passed_tests;
#define ASSERT(cond, msg) do { total_tests++; if (!(cond)) printf("  [FAIL] %s\n", msg); else { printf("  [PASS] %s\n", msg); passed_tests++; } } while(0)

void test_gps_all(void)
{
    printf("--- GPS/北斗模块测试 ---\n");

    gps_data_t data;

    ASSERT(gps_init() == HAL_OK, "GPS初始化");

    /* 模拟喂入 NMEA 数据 */
    const char *gga = "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47";
    for (int i = 0; gga[i] != '\0'; i++) {
        gps_feed_byte((uint8_t)gga[i]);
    }

    ASSERT(gps_get_data(&data) == HAL_OK, "获取GPS数据");
    ASSERT(data.fix_type >= GPS_FIX_3D, "3D定位");
    ASSERT(data.satellites_used == 8, "卫星数: 8");
    ASSERT(data.latitude > 48 && data.latitude < 49, "纬度范围正确");

    /* 模拟 RMC 数据 */
    const char *rmc = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A";
    for (int i = 0; rmc[i] != '\0'; i++) {
        gps_feed_byte((uint8_t)rmc[i]);
    }

    ASSERT(gps_get_data(&data) == HAL_OK, "获取RMC数据");
    ASSERT(data.speed_kmh > 40, "速度解析正确");
    ASSERT(data.course_deg > 80 && data.course_deg < 90, "航向解析正确");

    /* 数据有效性 */
    ASSERT(gps_data_is_valid(&data) == true, "GPS数据有效");

    /* Haversine 距离计算 */
    float dist, bearing;
    gps_calc_distance_bearing(48.1173, 11.5167, 48.1175, 11.5170, &dist, &bearing);
    ASSERT(dist > 0 && dist < 100, "距离计算合理 (0-100m)");
    ASSERT(bearing >= 0 && bearing <= 360, "方位角在0-360范围");

    gps_deinit();
    printf("\n");
}

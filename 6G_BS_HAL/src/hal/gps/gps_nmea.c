#include "hal/hal_gps.h"
#include "hal/hal_common.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============ 内部变量 ============ */
static bool      gps_initialized = false;
static gps_data_t gps_data;
static char       nmea_buffer[NMEA_BUFFER_SIZE];
static uint16_t   nmea_index = 0;
static bool       nmea_in_sentence = false;

/* ============ 静态函数 ============ */
static void     nmea_parse_gpgga(const char *fields[], int field_count);
static void     nmea_parse_gprmc(const char *fields[], int field_count);
static uint8_t  nmea_checksum(const char *sentence);
static double   nmea_to_decimal(const char *nmea_coord, char direction);

/* ============ 初始化 ============ */
hal_status_t gps_init(void)
{
    if (gps_initialized) return HAL_OK;

    printf("[GPS] 初始化 GPS/北斗模块...\n");

    /* 初始化 UART */
    // uart_init(UART_GPS, 115200);

    /* 清空缓冲区 */
    memset(nmea_buffer, 0, sizeof(nmea_buffer));
    nmea_index = 0;
    nmea_in_sentence = false;

    memset(&gps_data, 0, sizeof(gps_data_t));

    gps_initialized = true;
    printf("[GPS] GPS/北斗模块初始化完成\n");
    return HAL_OK;
}

hal_status_t gps_deinit(void)
{
    gps_initialized = false;
    return HAL_OK;
}

/* ============ NMEA 数据喂入 ============ */
void gps_feed_byte(uint8_t byte)
{
    if (!gps_initialized) return;

    /* 检测帧起始 '$' */
    if (byte == '$') {
        nmea_index = 0;
        nmea_in_sentence = true;
    }

    if (!nmea_in_sentence) return;

    /* 检测帧结束 '\n' */
    if (byte == '\n' || byte == '\r') {
        if (nmea_index > 0) {
            nmea_buffer[nmea_index] = '\0';

            /* 按逗号分割字段 */
            const char *fields[NMEA_MAX_FIELDS];
            int field_count = 0;
            const char *token = strtok(nmea_buffer, ",");
            while (token && field_count < NMEA_MAX_FIELDS) {
                fields[field_count++] = token;
                token = strtok(NULL, ",");
            }

            /* 判断帧类型 */
            if (field_count > 0) {
                if (strstr(fields[0], "GPGGA") || strstr(fields[0], "BDGGA")) {
                    nmea_parse_gpgga(fields, field_count);
                } else if (strstr(fields[0], "GPRMC") || strstr(fields[0], "BDRMC")) {
                    nmea_parse_gprmc(fields, field_count);
                }
            }
        }
        nmea_in_sentence = false;
        nmea_index = 0;
        return;
    }

    /* 缓存字符 */
    if (nmea_index < NMEA_BUFFER_SIZE - 1) {
        nmea_buffer[nmea_index++] = (char)byte;
    }
}

/* ============ 获取 GPS 数据 ============ */
hal_status_t gps_get_data(gps_data_t *data)
{
    if (!gps_initialized) return HAL_NOT_INITIALIZED;
    if (!data) return HAL_INVALID_PARAM;

    memcpy(data, &gps_data, sizeof(gps_data_t));
    return HAL_OK;
}

/* ============ 数据有效性检查 ============ */
bool gps_data_is_valid(const gps_data_t *data)
{
    if (!data) return false;
    return (data->fix_type >= GPS_FIX_3D) && (data->hdop < 5.0f);
}

/* ============ Haversine 公式计算距离和方位 ============ */
void gps_calc_distance_bearing(double lat1, double lon1,
                                double lat2, double lon2,
                                float *distance_m, float *bearing_deg)
{
    double lat1_r = lat1 * M_PI / 180.0;
    double lon1_r = lon1 * M_PI / 180.0;
    double lat2_r = lat2 * M_PI / 180.0;
    double lon2_r = lon2 * M_PI / 180.0;

    double dlat = lat2_r - lat1_r;
    double dlon = lon2_r - lon1_r;

    /* Haversine */
    double a = sin(dlat / 2) * sin(dlat / 2) +
               cos(lat1_r) * cos(lat2_r) * sin(dlon / 2) * sin(dlon / 2);
    double c = 2 * atan2(sqrt(a), sqrt(1 - a));
    *distance_m = (float)(6371000.0 * c);  /* 地球半径 6371km */

    /* 方位角 */
    double y = sin(dlon) * cos(lat2_r);
    double x = cos(lat1_r) * sin(lat2_r) - sin(lat1_r) * cos(lat2_r) * cos(dlon);
    *bearing_deg = (float)(atan2(y, x) * 180.0 / M_PI);
    if (*bearing_deg < 0) *bearing_deg += 360.0f;
}

/* ============ NMEA 解析实现 ============ */

/**
 * $GPGGA 格式:
 * $GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47
 *         时间,  纬度,   N, 经度,    E,定位,卫星数,HDOP,海拔
 */
static void nmea_parse_gpgga(const char *fields[], int field_count)
{
    if (field_count < 10) return;

    /* 定位状态 */
    int fix = atoi(fields[6]);
    switch (fix) {
    case 0: gps_data.fix_type = GPS_FIX_NONE; break;
    case 1: gps_data.fix_type = GPS_FIX_3D;   break;
    case 2: gps_data.fix_type = GPS_FIX_DGPS; break;
    default: break;
    }

    /* 卫星数 */
    gps_data.satellites_used = (uint8_t)atoi(fields[7]);

    /* HDOP */
    gps_data.hdop = (float)atof(fields[8]);

    /* 海拔 */
    if (field_count > 9) {
        gps_data.altitude_m = (float)atof(fields[9]);
    }

    /* 经纬度 */
    if (strlen(fields[2]) > 0 && strlen(fields[4]) > 0) {
        gps_data.latitude  = nmea_to_decimal(fields[2], fields[3][0]);
        gps_data.longitude = nmea_to_decimal(fields[4], fields[5][0]);
    }
}

/**
 * $GPRMC 格式:
 * $GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A
 *         时间, 状态,纬度,   N,经度,    E,速度,航向,日期
 */
static void nmea_parse_gprmc(const char *fields[], int field_count)
{
    if (field_count < 9) return;

    /* 状态: A=有效 V=无效 */
    if (fields[2][0] != 'A') {
        gps_data.fix_type = GPS_FIX_NONE;
        return;
    }

    /* 速度 (节 -> km/h) */
    gps_data.speed_kmh = (float)(atof(fields[7]) * 1.852);

    /* 航向 */
    gps_data.course_deg = (float)atof(fields[8]);
}

/* ============ NMEA 坐标转十进制 ============ */
static double nmea_to_decimal(const char *nmea_coord, char direction)
{
    /* NMEA格式: DDMM.MMMM 或 DDDMM.MMMM */
    char dot_pos = '.';
    int len = strlen(nmea_coord);

    /* 找到小数点位置 */
    int dot_idx = 0;
    for (int i = 0; i < len; i++) {
        if (nmea_coord[i] == dot_pos) {
            dot_idx = i;
            break;
        }
    }

    /* 纬度: DDMM.MMMM -> DD + MM.MMMM/60 */
    /* 经度: DDDMM.MMMM -> DDD + MM.MMMM/60 */
    int deg_len = (dot_idx >= 5) ? 3 : 2;  /* 经度3位，纬度2位 */

    char deg_str[4] = {0};
    strncpy(deg_str, nmea_coord, deg_len);
    double degrees = atof(deg_str);

    char min_str[16] = {0};
    strcpy(min_str, nmea_coord + deg_len);
    double minutes = atof(min_str);

    double decimal = degrees + minutes / 60.0;

    if (direction == 'S' || direction == 'W') {
        decimal = -decimal;
    }

    return decimal;
}

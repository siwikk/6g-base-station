/**
 * 手持6G通讯车载移动基站机器控制系统
 * 硬件抽象层 (HAL) - 主程序
 *
 * 编译: mkdir build && cd build && cmake .. && make
 * 运行: ./bs_hal
 */

#include "hal/hal_manager.h"
#include "main/hal_scheduler.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <time.h>

/* ============ 全局状态 ============ */
static volatile bool keep_running = true;

/* ============ 信号处理 ============ */
void signal_handler(int sig)
{
    (void)sig;
    printf("\n[MAIN] 收到退出信号，正在关闭...\n");
    keep_running = false;
}

/* ============ 日志回调 ============ */
void on_log(hal_log_level_t level, const char *module, const char *msg)
{
    const char *level_str[] = { "DEBUG", "INFO", "WARN", "ERROR", "FATAL" };
    printf("[%-6s][%-8s] %s\n", level_str[level], module, msg);
}

/* ============ 数据上报回调 ============ */
void on_data(const hal_system_state_t *state)
{
    /* 此函数会被调度器周期性调用 */
    /* 在这里将数据通过 MQTT/gRPC 上报到 HMI 或云端 */
    static int count = 0;
    count++;

    if (count % 10 == 0) {  /* 每10次打印一次 */
        printf("\n========== HAL 系统状态报告 ==========\n");
        printf("RF:     %u MHz, %d dBm, %d°C\n",
               state->rf.frequency_mhz, state->rf.tx_power_dbm,
               (int)state->rf.pa_temperature_c);
        printf("ANT:    方位=%.1f°, 俯仰=%.1f°\n",
               state->antenna.azimuth_deg, state->antenna.elevation_deg);
        printf("PWR:    %s, %.1fV, %.1fA, %d%%\n",
               state->power.source == POWER_SRC_BATTERY ? "电池" :
               state->power.source == POWER_SRC_GENERATOR ? "发电机" : "市电",
               state->power.voltage_v, state->power.current_a,
               state->power.battery_soc_pct);
        printf("GPS:    %.4f, %.4f, %.1f km/h, %d星\n",
               state->gps.latitude, state->gps.longitude,
               state->gps.speed_kmh, state->gps.satellites_used);
        printf("SENSOR: %.1f°C, %.1f%%, IMU(%.2f,%.2f,%.2f)\n",
               state->temp_hum.temperature_c, state->temp_hum.humidity_pct,
               state->imu.accel_x, state->imu.accel_y, state->imu.accel_z);
        printf("======================================\n\n");
    }
}

/* ============ 告警回调 ============ */
void on_alarm(hal_module_id_t module, const char *type, const char *msg)
{
    const char *module_names[] = { "", "RF", "ANTENNA", "POWER", "GPS", "SENSOR" };
    if (module >= 1 && module <= 5) {
        printf("[ALARM][%s] %s: %s\n",
               module_names[module], type, msg);
    }
}

/* ============ 调度任务函数 ============ */

/* 任务1: 采集数据 (1000ms) */
hal_status_t task_collect_data(void)
{
    return hal_collect_all();
}

/* 任务2: GPS 数据模拟喂入 (100ms) */
static int gps_sim_index = 0;
hal_status_t task_gps_simulate(void)
{
    /* 模拟GPS UART数据 */
    const char *nmea_examples[] = {
        "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47",
        "$GPGGA,123520,4807.039,N,01131.001,E,1,09,0.8,545.5,M,46.9,M,,*48",
        "$GPGGA,123521,4807.040,N,01131.002,E,1,10,0.7,545.6,M,46.9,M,,*49",
        "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A",
        "$GPRMC,123520,A,4807.039,N,01131.001,E,022.5,084.5,230394,003.1,W*6B"
    };

    const char *sentence = nmea_examples[gps_sim_index % 5];
    gps_feed_byte((uint8_t)'$');
    for (int i = 1; sentence[i] != '\0'; i++) {
        gps_feed_byte((uint8_t)sentence[i]);
    }
    gps_feed_byte((uint8_t)'\n');
    gps_sim_index++;
    return HAL_OK;
}

/* ============ 主函数 ============ */
int main(void)
{
    printf("\n");
    printf("========================================\n");
    printf(" 手持6G通讯车载移动基站 - HAL\n");
    printf(" Version 1.0.0\n");
    printf("========================================\n\n");

    /* 注册信号处理 */
    signal(SIGINT,  signal_handler);
    signal(SIGTERM, signal_handler);

    /* 初始化所有硬件模块 */
    hal_status_t ret = hal_init_all(on_log, on_data, on_alarm);
    if (ret != HAL_OK) {
        printf("[MAIN] HAL 初始化失败: %d\n", ret);
        return -1;
    }

    /* 部署天线到默认位置 */
    antenna_deploy();

    /* 初始化调度器 */
    scheduler_init();

    /* 注册任务 */
    scheduler_task_t task1 = {
        .name        = "data_collect",
        .type        = TASK_PERIODIC,
        .interval_ms = 1000,      /* 每秒采集一次 */
        .func        = task_collect_data,
        .enabled     = true
    };
    scheduler_register_task(&task1);

    scheduler_task_t task2 = {
        .name        = "gps_simulate",
        .type        = TASK_PERIODIC,
        .interval_ms = 200,       /* 200ms 模拟一次GPS数据 */
        .func        = task_gps_simulate,
        .enabled     = true
    };
    scheduler_register_task(&task2);

    printf("\n[MAIN] 系统启动完成，进入主循环...\n");
    printf("[MAIN] 按 Ctrl+C 停止\n\n");

    /* 运行调度器主循环 */
    scheduler_run();

    /* 清理 */
    hal_deinit_all();
    printf("[MAIN] 系统已安全关闭\n");

    return 0;
}

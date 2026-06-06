#ifndef HAL_COMMON_H
#define HAL_COMMON_H

#include <stdint.h>
#include <stdbool.h>

/* ============ 通用返回码 ============ */
typedef enum {
    HAL_OK       = 0,
    HAL_ERROR    = -1,
    HAL_TIMEOUT  = -2,
    HAL_BUSY     = -3,
    HAL_INVALID_PARAM = -4,
    HAL_NOT_INITIALIZED = -5,
    HAL_HARDWARE_FAULT  = -6
} hal_status_t;

/* ============ 模块ID ============ */
typedef enum {
    MODULE_RF      = 0x01,
    MODULE_ANTENNA = 0x02,
    MODULE_POWER   = 0x03,
    MODULE_GPS     = 0x04,
    MODULE_SENSOR  = 0x05
} hal_module_id_t;

/* ============ 日志级别 ============ */
typedef enum {
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR,
    LOG_FATAL
} hal_log_level_t;

/* ============ 日志回调函数指针 ============ */
typedef void (*hal_log_callback_t)(hal_log_level_t level, const char *module, const char *msg);

/* ============ 模块初始化/去初始化函数指针 ============ */
typedef hal_status_t (*hal_init_func_t)(void);
typedef hal_status_t (*hal_deinit_func_t)(void);

/* ============ 模块描述符 ============ */
typedef struct {
    hal_module_id_t  id;
    const char      *name;
    hal_init_func_t   init;
    hal_deinit_func_t deinit;
    bool              initialized;
} hal_module_t;

/* ============ 时间戳（微秒级） ============ */
typedef uint64_t hal_timestamp_us_t;

/* ============ 板级引脚定义（根据实际硬件修改） ============ */
/* SPI/I2C 总线 */
#define SPI_BUS_RF      0
#define SPI_BUS_ANTENNA 1
#define I2C_BUS_SENSOR  0

/* RF 控制引脚 */
#define PIN_RF_ENABLE    17
#define PIN_RF_PA_ON     18
#define PIN_RF_ADC_FB    19  /* 功放反馈ADC通道 */

/* 天线控制引脚 */
#define PIN_ANT_STEP     20
#define PIN_ANT_DIR      21
#define PIN_ANT_ENABLE   22
#define PIN_ANT_LIMIT_X 23
#define PIN_ANT_LIMIT_Y 24

/* 电源管理引脚 */
#define PIN_PWR_BAT_ADC  25
#define PIN_PWR_GEN_CTRL 26
#define PIN_PWR_MAIN_SW  27

/* GPS UART */
#define UART_GPS         1

/* 传感器 I2C 地址 */
#define I2C_ADDR_TEMP_HUM 0x44
#define I2C_ADDR_IMU      0x68
#define I2C_ADDR_VIB      0x1E

#endif /* HAL_COMMON_H */

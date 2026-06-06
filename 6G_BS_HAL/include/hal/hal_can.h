/**
 * @file can_vehicle_monitor.h
 * @brief CAN总线车辆状态监控 — CAN 2.0B协议解析、DBC信号解码
 *
 * 功能：CAN总线解析、车速/油量/电量/发动机状态
 * 算法：CAN 2.0B协议解析、DBC信号解码
 * 流程：CAN控制器初始化 → 接收CAN报文 → 按DBC映射表解析ID →
 *        提取信号位(车速/油量等) → 物理量换算 → 数据上报到主控
 */

#ifndef CAN_VEHICLE_MONITOR_H
#define CAN_VEHICLE_MONITOR_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========== CAN 报文结构 ========== */

/** CAN 2.0B 扩展帧 (29位ID) */
#define CAN_ID_EXTENDED 0x80000000U

/** CAN 帧结构 */
typedef struct {
    uint32_t id;            /**< CAN ID (11位标准帧 或 29位扩展帧) */
    uint8_t  is_extended;   /**< 是否为扩展帧 */
    uint8_t  is_remote;     /**< 是否为远程帧 */
    uint8_t  dlc;           /**< 数据长度 (0-8) */
    uint8_t  data[8];       /**< 数据负载 */
    uint64_t timestamp_us;  /**< 时间戳(微秒) */
} can_frame_t;

/* ========== 车辆信号定义 (DBC映射) ========== */

/** 常用CAN ID映射 (示例值，实际按车型DBC配置) */
#define CAN_ID_ENGINE_STATUS    0x0C000001  /**< 发动机状态 */
#define CAN_ID_VEHICLE_SPEED    0x0C000002  /**< 车速 */
#define CAN_ID_FUEL_LEVEL       0x0C000003  /**< 油量/电量 */
#define CAN_ID_ENGINE_RPM       0x0C000004  /**< 发动机转速 */
#define CAN_ID_COOLANT_TEMP     0x0C000005  /**< 冷却液温度 */
#define CAN_ID_BATTERY_VOLTAGE  0x0C000006  /**< 电池电压 */
#define CAN_ID_ODOMETER         0x0C000007  /**< 里程表 */
#define CAN_ID_GEAR_POSITION    0x0C000008  /**< 档位 */
#define CAN_ID_BRAKE_STATUS     0x0C000009  /**< 制动状态 */

/* ========== 车辆综合状态 ========== */

typedef enum {
    ENGINE_OFF      = 0,
    ENGINE_IDLE     = 1,
    ENGINE_RUNNING  = 2,
    ENGINE_ERROR    = 3
} engine_state_t;

typedef enum {
    GEAR_PARK       = 0,
    GEAR_REVERSE    = 1,
    GEAR_NEUTRAL    = 2,
    GEAR_DRIVE      = 3,
    GEAR_UNKNOWN    = 0xFF
} gear_position_t;

/** 车辆状态快照 */
typedef struct {
    /* 动力系统 */
    engine_state_t engine_state;    /**< 发动机状态 */
    uint16_t       engine_rpm;      /**< 发动机转速 (rpm) */
    uint8_t        coolant_temp_c;  /**< 冷却液温度 (℃) */

    /* 行驶状态 */
    uint8_t        vehicle_speed_kmh;   /**< 车速 (km/h) */
    uint32_t       odometer_km;         /**< 里程 (km) */
    gear_position_t gear;               /**< 档位 */

    /* 能源状态 */
    uint8_t        fuel_level_pct;      /**< 油量百分比 (0-100) */
    float          battery_voltage_v;   /**< 电池电压 (V) */
    uint8_t        battery_soc_pct;     /**< 电池SOC (0-100%) */

    /* 制动 */
    bool           brake_applied;       /**< 刹车是否踩下 */

    /* 时间戳 */
    uint64_t       last_update_us;      /**< 最后更新时间 */
} vehicle_status_t;

/* ========== CAN回调类型 ========== */

/** 车辆状态变化回调 */
typedef void (*vehicle_status_callback_t)(const vehicle_status_t *status);

/* ========== API 函数声明 ========== */

/**
 * @brief 初始化CAN总线监控模块
 * @param can_device CAN设备路径（如 "can0"）
 * @param callback   状态变化回调函数
 * @return 0=成功, 负值=错误码
 */
int can_monitor_init(const char *can_device, vehicle_status_callback_t callback);

/**
 * @brief 关闭CAN监控模块
 */
void can_monitor_deinit(void);

/**
 * @brief 处理接收到的CAN帧
 * @param frame 指向CAN帧的指针
 * @return 0=成功
 */
int can_frame_process(const can_frame_t *frame);

/**
 * @brief 获取最新车辆状态
 * @param status 输出参数，填充当前状态
 * @return 0=成功, -1=无数据
 */
int can_get_vehicle_status(vehicle_status_t *status);

/**
 * @brief 注册自定义CAN ID信号解析器
 * @param can_id     CAN ID
 * @param parser     解析回调 (输入: data[8], 输出: 解析后的浮点值)
 * @param signal_name 信号名称
 * @return 0=成功
 */
int can_register_signal_parser(uint32_t can_id,
                                float (*parser)(const uint8_t data[8]),
                                const char *signal_name);

/**
 * @brief 获取CAN总线统计信息
 * @return 接收帧总数
 */
uint32_t can_get_rx_frame_count(void);

/**
 * @brief 获取CAN总线错误计数
 * @return 错误帧总数
 */
uint32_t can_get_error_count(void);

#ifdef __cplusplus
}
#endif

#endif /* CAN_VEHICLE_MONITOR_H */

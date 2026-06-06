/**
 * @file can_vehicle_monitor.c
 * @brief CAN总线车辆状态监控 — 实现
 */

#include "hal_can.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

/* ========== 内部数据结构 ========== */

/** DBC信号映射条目 */
typedef struct {
    uint32_t can_id;
    float (*parser)(const uint8_t data[8]);
    char signal_name[32];
} dbc_entry_t;

/** 模块内部状态 */
static struct {
    bool initialized;
    vehicle_status_t current_status;
    vehicle_status_callback_t callback;
    uint32_t rx_frame_count;
    uint32_t error_count;

    dbc_entry_t *dbc_map;
    int dbc_count;
    int dbc_capacity;
} g_can = {0};

/* ========== 默认信号解析器 ========== */

/** 车速解析: data[0:1] = 车速(km/h), 比例因子 0.05625 */
static float parse_vehicle_speed(const uint8_t data[8]) {
    uint16_t raw = (uint16_t)(data[1] << 8) | data[0];
    return raw * 0.05625f;
}

/** 发动机转速: data[2:3] = rpm, 比例因子 0.125 */
static float parse_engine_rpm(const uint8_t data[8]) {
    uint16_t raw = (uint16_t)(data[3] << 8) | data[2];
    return raw * 0.125f;
}

/** 油量/电量: data[0] = 百分比 (0-100) */
static float parse_fuel_level(const uint8_t data[8]) {
    return (float)data[0];
}

/** 冷却液温度: data[1] - 40 = ℃ */
static float parse_coolant_temp(const uint8_t data[8]) {
    return (float)((int)data[1] - 40);
}

/** 电池电压: data[4:5] = 电压, 比例因子 0.1 */
static float parse_battery_voltage(const uint8_t data[8]) {
    uint16_t raw = (uint16_t)(data[5] << 8) | data[4];
    return raw * 0.1f;
}

/** 发动机状态: data[0] bit[0:1] */
static float parse_engine_state(const uint8_t data[8]) {
    return (float)(data[0] & 0x03);
}

/** 里程表: data[0:3] = 里程(km) */
static float parse_odometer(const uint8_t data[8]) {
    uint32_t raw = (uint32_t)(data[3] << 24) | (data[2] << 16) | (data[1] << 8) | data[0];
    return (float)raw;
}

/** 档位: data[0] bit[4:7] */
static float parse_gear_position(const uint8_t data[8]) {
    return (float)((data[0] >> 4) & 0x0F);
}

/** 制动状态: data[0] bit[0] */
static float parse_brake_status(const uint8_t data[8]) {
    return (float)(data[0] & 0x01);
}

/* ========== 初始化与反初始化 ========== */

int can_monitor_init(const char *can_device, vehicle_status_callback_t callback) {
    if (g_can.initialized) {
        return -1; /* 已初始化 */
    }

    memset(&g_can.current_status, 0, sizeof(vehicle_status_t));
    g_can.current_status.gear = GEAR_UNKNOWN;
    g_can.callback = callback;
    g_can.rx_frame_count = 0;
    g_can.error_count = 0;

    /* 初始化 DBC 映射表 */
    g_can.dbc_capacity = 16;
    g_can.dbc_map = (dbc_entry_t *)calloc(g_can.dbc_capacity, sizeof(dbc_entry_t));
    g_can.dbc_count = 0;

    /* 注册默认DBC映射 */
    can_register_signal_parser(CAN_ID_VEHICLE_SPEED,   parse_vehicle_speed,  "VehicleSpeed");
    can_register_signal_parser(CAN_ID_ENGINE_RPM,      parse_engine_rpm,     "EngineRPM");
    can_register_signal_parser(CAN_ID_FUEL_LEVEL,       parse_fuel_level,     "FuelLevel");
    can_register_signal_parser(CAN_ID_COOLANT_TEMP,     parse_coolant_temp,   "CoolantTemp");
    can_register_signal_parser(CAN_ID_BATTERY_VOLTAGE,  parse_battery_voltage,"BatteryVoltage");
    can_register_signal_parser(CAN_ID_ENGINE_STATUS,    parse_engine_state,   "EngineState");
    can_register_signal_parser(CAN_ID_ODOMETER,         parse_odometer,       "Odometer");
    can_register_signal_parser(CAN_ID_GEAR_POSITION,    parse_gear_position,  "GearPosition");
    can_register_signal_parser(CAN_ID_BRAKE_STATUS,     parse_brake_status,   "BrakeStatus");

    g_can.initialized = true;
    printf("[CAN] 初始化完成, 设备=%s, DBC映射=%d条\n", can_device, g_can.dbc_count);
    return 0;
}

void can_monitor_deinit(void) {
    if (!g_can.initialized) return;

    if (g_can.dbc_map) {
        free(g_can.dbc_map);
        g_can.dbc_map = NULL;
    }
    g_can.initialized = false;
    printf("[CAN] 已关闭\n");
}

/* ========== DBC信号注册 ========== */

int can_register_signal_parser(uint32_t can_id,
                                float (*parser)(const uint8_t data[8]),
                                const char *signal_name) {
    if (!g_can.initialized || !parser) return -1;

    /* 动态扩容 */
    if (g_can.dbc_count >= g_can.dbc_capacity) {
        int new_cap = g_can.dbc_capacity * 2;
        dbc_entry_t *new_map = (dbc_entry_t *)realloc(g_can.dbc_map,
                                                       new_cap * sizeof(dbc_entry_t));
        if (!new_map) return -2;
        g_can.dbc_map = new_map;
        g_can.dbc_capacity = new_cap;
    }

    dbc_entry_t *entry = &g_can.dbc_map[g_can.dbc_count];
    entry->can_id = can_id;
    entry->parser = parser;
    if (signal_name) {
        strncpy(entry->signal_name, signal_name, sizeof(entry->signal_name) - 1);
    }
    g_can.dbc_count++;
    return 0;
}

/* ========== CAN帧处理 ========== */

int can_frame_process(const can_frame_t *frame) {
    if (!g_can.initialized || !frame) return -1;

    g_can.rx_frame_count++;

    /* DLC 检查 */
    if (frame->dlc > 8) {
        g_can.error_count++;
        return -2;
    }

    /* 遍历DBC映射表查找匹配的CAN ID */
    dbc_entry_t *matched = NULL;
    for (int i = 0; i < g_can.dbc_count; i++) {
        if (g_can.dbc_map[i].can_id == frame->id) {
            matched = &g_can.dbc_map[i];
            break;
        }
    }

    if (!matched) return 0; /* 未注册的ID，静默忽略 */

    /* 调用解析器 */
    float value = matched->parser(frame->data);

    /* 更新车辆状态 */
    vehicle_status_t *s = &g_can.current_status;

    if (frame->id == CAN_ID_VEHICLE_SPEED) {
        s->vehicle_speed_kmh = (uint8_t)value;
    } else if (frame->id == CAN_ID_ENGINE_RPM) {
        s->engine_rpm = (uint16_t)value;
    } else if (frame->id == CAN_ID_FUEL_LEVEL) {
        s->fuel_level_pct = (uint8_t)value;
    } else if (frame->id == CAN_ID_COOLANT_TEMP) {
        s->coolant_temp_c = (uint8_t)value;
    } else if (frame->id == CAN_ID_BATTERY_VOLTAGE) {
        s->battery_voltage_v = value;
        s->battery_soc_pct = (uint8_t)((value - 11.0f) / (12.6f - 11.0f) * 100.0f);
        if (s->battery_soc_pct > 100) s->battery_soc_pct = 100;
        if (s->battery_soc_pct < 0)   s->battery_soc_pct = 0;
    } else if (frame->id == CAN_ID_ENGINE_STATUS) {
        s->engine_state = (engine_state_t)((uint8_t)value & 0x03);
    } else if (frame->id == CAN_ID_ODOMETER) {
        s->odometer_km = (uint32_t)value;
    } else if (frame->id == CAN_ID_GEAR_POSITION) {
        s->gear = (gear_position_t)((uint8_t)value & 0x0F);
    } else if (frame->id == CAN_ID_BRAKE_STATUS) {
        s->brake_applied = (value > 0.5f);
    }

    s->last_update_us = frame->timestamp_us;

    /* 触发回调 */
    if (g_can.callback) {
        g_can.callback(s);
    }

    return 0;
}

/* ========== 查询接口 ========== */

int can_get_vehicle_status(vehicle_status_t *status) {
    if (!g_can.initialized || !status) return -1;
    if (g_can.current_status.last_update_us == 0) return -1; /* 无数据 */
    memcpy(status, &g_can.current_status, sizeof(vehicle_status_t));
    return 0;
}

uint32_t can_get_rx_frame_count(void) {
    return g_can.rx_frame_count;
}

uint32_t can_get_error_count(void) {
    return g_can.error_count;
}

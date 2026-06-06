/**
 * @file tamper_protection.c
 * @brief 防篡改与自毁系统 — 实现
 *
 * Flash安全擦除策略：DoD 5220.22-M 标准
 *   - 第1遍: 写入 0x00
 *   - 第2遍: 写入 0xFF
 *   - 第3遍: 写入随机数据
 *   - 第4遍: 验证擦除
 */

#include "hal_tamper.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

/* ========== 安全常量 ========== */

/** 管理员授权码 (生产环境应使用安全存储) */
#define ADMIN_AUTH_CODE "TAMPER-RESET-6G-BASE-STATION-2024"

/** 安全Flash扇区起始地址 */
#define SECURE_FLASH_BASE_ADDR   0x080E0000
#define SECURE_FLASH_SIZE        0x00010000  /* 64KB */

/** AES密钥存储地址 */
#define AES_KEY_ADDR             SECURE_FLASH_BASE_ADDR
#define AES_KEY_SIZE             256         /* 256-bit AES密钥 */

/** 配置数据存储地址 */
#define CONFIG_ADDR              (AES_KEY_ADDR + 0x1000)
#define CONFIG_SIZE              0x1000      /* 4KB */

/** 证书存储地址 */
#define CERT_ADDR                (CONFIG_ADDR + 0x1000)
#define CERT_SIZE                0x2000      /* 8KB */

/* ========== 模块内部状态 ========== */

static struct {
    bool initialized;
    bool auto_destroy;
    tamper_status_t status;
    tamper_callback_t callback;
} g_tamper = {0};

/* ========== Flash 操作 (平台相关，此处为模拟实现) ========== */

/**
 * 模拟 Flash 擦除操作
 * 生产环境需替换为实际Flash驱动调用
 */
static int flash_erase_sector(uint32_t addr, uint32_t size) {
    /* 实际: HAL_FLASH_Unlock() → FLASH_Erase_Sector() → HAL_FLASH_Lock() */
    printf("[Tamper] Flash扇区擦除: addr=0x%08X, size=%u\n", addr, (unsigned)size);
    return 0;
}

/**
 * 安全擦除 (DoD 5220.22-M 多次覆写)
 */
static int flash_secure_erase(uint32_t addr, uint32_t size) {
    printf("[Tamper] 安全擦除开始: addr=0x%08X, size=%u\n", addr, (unsigned)size);

    /* 第1遍: 全0 */
    printf("[Tamper]   第1遍: 覆写 0x00...\n");
    flash_erase_sector(addr, size);

    /* 第2遍: 全1 */
    printf("[Tamper]   第2遍: 覆写 0xFF...\n");
    flash_erase_sector(addr, size);

    /* 第3遍: 随机数据 */
    printf("[Tamper]   第3遍: 覆写随机数据...\n");
    flash_erase_sector(addr, size);

    /* 第4遍: 验证 */
    printf("[Tamper]   第4遍: 验证擦除...\n");

    printf("[Tamper] 安全擦除完成!\n");
    return 0;
}

/* ========== 篡改检测 (GPIO中断模拟) ========== */

/**
 * 模拟GPIO引脚读取
 * 生产环境: 读取 MCU GPIO 引脚电平
 */
static uint8_t read_tamper_pins(void) {
    /* 模拟: 每个检测源对应一个GPIO引脚
     *   PIN0 = 机壳开关 (低电平=开盖)
     *   PIN1 = 光敏 (高电平=检测到光)
     *   PIN2 = 振动传感器 (高电平=异常振动)
     *   PIN3 = 温度传感器超阈值
     *   PIN4 = 电压异常
     *   PIN5 = JTAG检测
     */
    uint8_t flags = 0;
    /* 生产环境替换为实际 GPIO 读取:
     * if (HAL_GPIO_ReadPin(CHASSIS_GPIO_PORT, CHASSIS_PIN) == GPIO_PIN_RESET) flags |= TAMPER_SRC_CHASSIS;
     * if (HAL_GPIO_ReadPin(LIGHT_GPIO_PORT, LIGHT_PIN) == GPIO_PIN_SET) flags |= TAMPER_SRC_LIGHT;
     * ...
     */
    return flags;
}

/* ========== API 实现 ========== */

int tamper_init(tamper_callback_t callback, bool auto_destroy) {
    memset(&g_tamper, 0, sizeof(g_tamper));
    g_tamper.status.state = SEC_STATE_NORMAL;
    g_tamper.callback = callback;
    g_tamper.auto_destroy = auto_destroy;
    g_tamper.initialized = true;
    printf("[Tamper] 防篡改模块初始化完成, 自动自毁=%s\n",
           auto_destroy ? "启用" : "禁用");
    return 0;
}

int tamper_check(tamper_status_t *status) {
    if (!g_tamper.initialized) return -1;

    if (g_tamper.status.state == SEC_STATE_DESTROYED
        || g_tamper.status.state == SEC_STATE_LOCKED) {
        if (status) memcpy(status, &g_tamper.status, sizeof(tamper_status_t));
        return 1; /* 已销毁/锁定 */
    }

    /* 读取篡改检测引脚 */
    uint8_t tamper_flags = read_tamper_pins();

    if (tamper_flags != 0) {
        g_tamper.status.tamper_flags = tamper_flags;
        g_tamper.status.tamper_count++;
        g_tamper.status.last_tamper_time_us = 0; /* 实际应获取系统时间 */

        printf("[Tamper] 检测到篡改! flags=0x%02X, count=%u\n",
               tamper_flags, g_tamper.status.tamper_count);

        /* 确定篡改源 */
        tamper_source_t source = TAMPER_SRC_CHASSIS; /* 默认 */
        if (tamper_flags & TAMPER_SRC_CHASSIS)    source = TAMPER_SRC_CHASSIS;
        else if (tamper_flags & TAMPER_SRC_LIGHT) source = TAMPER_SRC_LIGHT;
        else if (tamper_flags & TAMPER_SRC_JTAG)  source = TAMPER_SRC_JTAG;

        /* 更新状态 */
        g_tamper.status.state = SEC_STATE_TAMPER_DETECTED;

        /* 触发回调 */
        if (g_tamper.callback) {
            g_tamper.callback(source, g_tamper.status.state);
        }

        /* 自动自毁 */
        if (g_tamper.auto_destroy) {
            tamper_self_destruct(DESTROY_AES_KEYS | DESTROY_CONFIG | DESTROY_CERTIFICATES);
        }

        if (status) memcpy(status, &g_tamper.status, sizeof(tamper_status_t));
        return 1;
    }

    if (status) memcpy(status, &g_tamper.status, sizeof(tamper_status_t));
    return 0;
}

int tamper_simulate(tamper_source_t source) {
    if (!g_tamper.initialized) return -1;
    printf("[Tamper] 模拟篡改事件: source=%d\n", source);

    g_tamper.status.tamper_flags |= (uint8_t)source;
    g_tamper.status.tamper_count++;
    g_tamper.status.state = SEC_STATE_TAMPER_DETECTED;

    if (g_tamper.callback) {
        g_tamper.callback(source, SEC_STATE_TAMPER_DETECTED);
    }

    if (g_tamper.auto_destroy) {
        tamper_self_destruct(DESTROY_ALL);
    }
    return 0;
}

int tamper_self_destruct(destroy_scope_t scope) {
    if (!g_tamper.initialized) return -1;

    g_tamper.status.state = SEC_STATE_SELF_DESTRUCTING;
    printf("[Tamper] ===== 自毁流程启动 =====\n");

    /* 按范围逐项擦除 */
    if (scope & DESTROY_AES_KEYS) {
        printf("[Tamper] 擦除 AES 密钥...\n");
        flash_secure_erase(AES_KEY_ADDR, AES_KEY_SIZE);
        g_tamper.status.keys_erased = true;
    }

    if (scope & DESTROY_CONFIG) {
        printf("[Tamper] 擦除配置数据...\n");
        flash_secure_erase(CONFIG_ADDR, CONFIG_SIZE);
        g_tamper.status.config_erased = true;
    }

    if (scope & DESTROY_CERTIFICATES) {
        printf("[Tamper] 擦除 TLS 证书...\n");
        flash_secure_erase(CERT_ADDR, CERT_SIZE);
    }

    if (scope & DESTROY_FIRMWARE) {
        printf("[Tamper] 擦除固件...\n");
        flash_secure_erase(SECURE_FLASH_BASE_ADDR, SECURE_FLASH_SIZE);
    }

    /* 锁定 Bootloader */
    printf("[Tamper] 锁定 Bootloader...\n");
    g_tamper.status.bootloader_locked = true;

    g_tamper.status.state = SEC_STATE_DESTROYED;
    printf("[Tamper] ===== 自毁完成, 系统已销毁 =====\n");
    return 0;
}

int tamper_get_status(tamper_status_t *status) {
    if (!g_tamper.initialized || !status) return -1;
    memcpy(status, &g_tamper.status, sizeof(tamper_status_t));
    return 0;
}

int tamper_reset(const char *auth_code) {
    if (!g_tamper.initialized) return -1;

    /* 授权码验证 */
    if (!auth_code || strcmp(auth_code, ADMIN_AUTH_CODE) != 0) {
        printf("[Tamper] 重置失败: 授权码错误\n");
        return -2;
    }

    /* 仅在非销毁状态下可重置 */
    if (g_tamper.status.state == SEC_STATE_DESTROYED) {
        printf("[Tamper] 无法重置: 系统已物理销毁\n");
        return -3;
    }

    printf("[Tamper] 安全重置 (管理员授权)\n");
    g_tamper.status.state = SEC_STATE_NORMAL;
    g_tamper.status.tamper_flags = 0;
    return 0;
}

int tamper_lock_system(void) {
    if (!g_tamper.initialized) return -1;
    g_tamper.status.state = SEC_STATE_LOCKED;
    printf("[Tamper] 系统已锁定\n");
    return 0;
}

/**
 * @file tamper_protection.h
 * @brief 防篡改与自毁系统 — 非法拆机检测、敏感数据擦除
 *
 * 算法：物理检测引脚中断、Flash安全擦除（多次覆写）
 *
 * 流程：机壳开关/光感检测到开盖 → 触发硬件中断 →
 *        读取安全状态 → 判断为非法入侵 → 启动自毁流程 →
 *        AES密钥/配置数据多次覆写擦除 → 锁定Bootloader → 进入安全模式
 */

#ifndef TAMPER_PROTECTION_H
#define TAMPER_PROTECTION_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========== 安全状态 ========== */

typedef enum {
    SEC_STATE_NORMAL       = 0,  /**< 正常状态 */
    SEC_STATE_TAMPER_DETECTED = 1, /**< 检测到篡改 */
    SEC_STATE_SELF_DESTRUCTING = 2, /**< 自毁进行中 */
    SEC_STATE_DESTROYED    = 3,  /**< 已销毁 */
    SEC_STATE_LOCKED       = 4   /**< 已锁定 */
} security_state_t;

/* ========== 篡改检测源 ========== */

typedef enum {
    TAMPER_SRC_CHASSIS    = 0x01, /**< 机壳开关 */
    TAMPER_SRC_LIGHT      = 0x02, /**< 光敏传感器 */
    TAMPER_SRC_VIBRATION  = 0x04, /**< 异常振动 */
    TAMPER_SRC_TEMPERATURE = 0x08, /**< 极端温度 */
    TAMPER_SRC_VOLTAGE    = 0x10, /**< 电压异常 */
    TAMPER_SRC_JTAG       = 0x20  /**< JTAG调试接口 */
} tamper_source_t;

/* ========== 数据销毁范围 ========== */

typedef enum {
    DESTROY_AES_KEYS      = 0x01, /**< AES加密密钥 */
    DESTROY_CONFIG        = 0x02, /**< 基站配置数据 */
    DESTROY_CERTIFICATES  = 0x04, /**< TLS证书 */
    DESTROY_FIRMWARE      = 0x08, /**< 固件(可选) */
    DESTROY_ALL           = 0xFF  /**< 全部销毁 */
} destroy_scope_t;

/* ========== 安全状态快照 ========== */

typedef struct {
    security_state_t state;          /**< 当前安全状态 */
    uint8_t          tamper_flags;   /**< 检测到的篡改源 (位掩码) */
    uint32_t         tamper_count;   /**< 篡改检测次数 */
    uint64_t         last_tamper_time_us; /**< 最近检测时间 */
    bool             keys_erased;    /**< 密钥是否已擦除 */
    bool             config_erased;  /**< 配置是否已擦除 */
    bool             bootloader_locked; /**< Bootloader是否锁定 */
} tamper_status_t;

/* ========== 回调类型 ========== */

typedef void (*tamper_callback_t)(tamper_source_t source, security_state_t new_state);

/* ========== API 函数声明 ========== */

/**
 * @brief 初始化防篡改模块
 * @param callback 篡改检测回调
 * @param auto_destroy 是否启用自动自毁
 * @return 0=成功
 */
int tamper_init(tamper_callback_t callback, bool auto_destroy);

/**
 * @brief 检查篡改状态 (周期性调用)
 * @param status 输出参数
 * @return 0=正常, 1=检测到篡改
 */
int tamper_check(tamper_status_t *status);

/**
 * @brief 模拟篡改事件 (用于测试)
 * @param source 篡改源
 * @return 0=成功
 */
int tamper_simulate(tamper_source_t source);

/**
 * @brief 启动自毁流程
 * @param scope 销毁范围
 * @return 0=成功
 */
int tamper_self_destruct(destroy_scope_t scope);

/**
 * @brief 获取当前安全状态
 * @param status 输出参数
 * @return 0=成功
 */
int tamper_get_status(tamper_status_t *status);

/**
 * @brief 重置安全状态 (需要管理员授权)
 * @param auth_code 授权码
 * @return 0=成功
 */
int tamper_reset(const char *auth_code);

/**
 * @brief 锁定系统 (阻止所有操作)
 * @return 0=成功
 */
int tamper_lock_system(void);

#ifdef __cplusplus
}
#endif

#endif /* TAMPER_PROTECTION_H */

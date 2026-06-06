#ifndef BS_OTA_H
#define BS_OTA_H

#include "core/ctrl_common.h"

/* ============ OTA状态 ============ */
typedef enum {
    OTA_IDLE,
    OTA_DOWNLOADING,
    OTA_VERIFYING,
    OTA_READY_TO_FLASH,
    OTA_FLASHING,
    OTA_COMPLETE,
    OTA_FAILED
} ota_state_t;

/* ============ 固件信息 ============ */
typedef struct {
    uint32_t    version_major;
    uint32_t    version_minor;
    uint32_t    version_patch;
    char        build_date[32];
    char        build_hash[64];
    uint32_t    firmware_size;
    uint32_t    crc32;
} firmware_info_t;

/* ============ OTA升级包头部 ============ */
typedef struct {
    uint32_t    magic;              /* 魔数 0x4F5441 */
    uint32_t    version_major;
    uint32_t    version_minor;
    uint32_t    version_patch;
    uint32_t    firmware_size;
    uint32_t    crc32;
    uint32_t    header_crc;         /* 头部CRC */
    uint8_t     reserved[32];
} ota_header_t;

/* ============ 升级包校验 ============ */
#define OTA_MAGIC           0x4F5441
#define OTA_BLOCK_SIZE      1024
#define OTA_MAX_RETRY       3

/* ============ API ============ */
ctrl_status_t ota_init(void);
ctrl_status_t ota_deinit(void);

/**
 * @brief 获取当前固件版本
 */
ctrl_status_t ota_get_current_version(firmware_info_t *info);

/**
 * @brief 开始OTA升级
 * @param total_size 固件总大小（字节）
 */
ctrl_status_t ota_start(uint32_t total_size);

/**
 * @brief 写入一块升级数据
 * @param block_index 块索引
 * @param data        数据
 * @param size        数据大小
 */
ctrl_status_t ota_write_block(uint32_t block_index, const uint8_t *data, uint32_t size);

/**
 * @brief 完成OTA升级（校验并触发重启）
 */
ctrl_status_t ota_finish(void);

/**
 * @brief 取消OTA升级
 */
ctrl_status_t ota_cancel(void);

/**
 * @brief 回滚到上一个版本
 */
ctrl_status_t ota_rollback(void);

/**
 * @brief 获取OTA状态
 */
ota_state_t ota_get_state(void);

#endif

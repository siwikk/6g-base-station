#include "core/bs_ota.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ============ 内部变量 ============ */
static ota_state_t     ota_state = OTA_IDLE;
static ota_header_t    ota_header;
static uint8_t        *firmware_buffer = NULL;
static uint32_t        bytes_written = 0;
static uint32_t        blocks_received = 0;
static bool            ota_initialized = false;

/* ============ 当前固件版本 ============ */
static const firmware_info_t current_firmware = {
    .version_major = 1,
    .version_minor = 0,
    .version_patch = 0,
    .build_date    = "2026-06-01",
    .build_hash    = "a1b2c3d4",
    .firmware_size = 0,
    .crc32         = 0
};

/* 备份区固件（用于回滚） */
static firmware_info_t backup_firmware;
static bool backup_available = false;

/* ============ CRC32 ============ */
static uint32_t calc_crc32(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFF;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 1) crc = (crc >> 1) ^ 0xEDB88320;
            else         crc >>= 1;
        }
    }
    return crc ^ 0xFFFFFFFF;
}

/* ============ 初始化 ============ */
ctrl_status_t ota_init(void)
{
    ota_state = OTA_IDLE;
    firmware_buffer = NULL;
    bytes_written = 0;
    blocks_received = 0;
    backup_available = false;
    ota_initialized = true;

    printf("[OTA] OTA升级模块初始化完成，当前版本: v%u.%u.%u\n",
           current_firmware.version_major,
           current_firmware.version_minor,
           current_firmware.version_patch);
    return CTRL_OK;
}

ctrl_status_t ota_deinit(void)
{
    if (firmware_buffer) {
        free(firmware_buffer);
        firmware_buffer = NULL;
    }
    ota_initialized = false;
    return CTRL_OK;
}

/* ============ 获取当前版本 ============ */
ctrl_status_t ota_get_current_version(firmware_info_t *info)
{
    if (!ota_initialized) return CTRL_NOT_INITIALIZED;
    if (!info) return CTRL_INVALID_PARAM;
    memcpy(info, &current_firmware, sizeof(firmware_info_t));
    return CTRL_OK;
}

/* ============ 开始OTA升级 ============ */
ctrl_status_t ota_start(uint32_t total_size)
{
    if (!ota_initialized) return CTRL_NOT_INITIALIZED;
    if (total_size == 0 || total_size > 1024 * 1024 * 64) { /* 最大64MB */
        printf("[OTA] 固件大小不合法: %u\n", total_size);
        return CTRL_INVALID_PARAM;
    }
    if (ota_state != OTA_IDLE) {
        printf("[OTA] 当前正在升级中\n");
        return CTRL_BUSY;
    }

    /* 分配固件缓冲区 */
    firmware_buffer = (uint8_t*)malloc(total_size);
    if (!firmware_buffer) {
        printf("[OTA] 内存不足\n");
        return CTRL_ERROR;
    }

    ota_state = OTA_DOWNLOADING;
    bytes_written = 0;
    blocks_received = 0;

    printf("[OTA] 开始升级，固件大小: %u bytes\n", total_size);
    return CTRL_OK;
}

/* ============ 写入一块数据 ============ */
ctrl_status_t ota_write_block(uint32_t block_index, const uint8_t *data, uint32_t size)
{
    if (!ota_initialized) return CTRL_NOT_INITIALIZED;
    if (ota_state != OTA_DOWNLOADING) return CTRL_ERROR;
    if (!data || size == 0 || size > OTA_BLOCK_SIZE) return CTRL_INVALID_PARAM;

    uint32_t offset = block_index * OTA_BLOCK_SIZE;
    memcpy(firmware_buffer + offset, data, size);
    bytes_written += size;
    blocks_received++;

    printf("[OTA] 收到数据块 #%u (%u bytes, 总计 %u)\n",
           block_index, size, bytes_written);
    return CTRL_OK;
}

/* ============ 完成升级 ============ */
ctrl_status_t ota_finish(void)
{
    if (!ota_initialized) return CTRL_NOT_INITIALIZED;
    if (ota_state != OTA_DOWNLOADING) return CTRL_ERROR;

    ota_state = OTA_VERIFYING;

    /* 验证头部魔数 */
    memcpy(&ota_header, firmware_buffer, sizeof(ota_header_t));
    if (ota_header.magic != OTA_MAGIC) {
        printf("[OTA] 固件头部魔数错误: 0x%08X\n", ota_header.magic);
        ota_cancel();
        return CTRL_ERROR;
    }

    /* CRC校验 */
    uint32_t calc = calc_crc32(firmware_buffer + sizeof(ota_header_t),
                                ota_header.firmware_size);
    if (calc != ota_header.crc32) {
        printf("[OTA] CRC校验失败: 计算=0x%08X, 期望=0x%08X\n",
               calc, ota_header.crc32);
        ota_cancel();
        return CTRL_ERROR;
    }

    /* 备份当前固件（用于回滚） */
    backup_firmware = current_firmware;
    backup_available = true;

    /* 写入Flash（模拟） */
    ota_state = OTA_FLASHING;
    printf("[OTA] 正在写入Flash...\n");
    // flash_erase(APP_PARTITION);
    // flash_write(APP_PARTITION, firmware_buffer, bytes_written);

    ota_state = OTA_COMPLETE;
    printf("[OTA] 升级完成! v%u.%u.%u -> v%u.%u.%u\n",
           current_firmware.version_major,
           current_firmware.version_minor,
           current_firmware.version_patch,
           ota_header.version_major,
           ota_header.version_minor,
           ota_header.version_patch);

    /* 释放缓冲区 */
    free(firmware_buffer);
    firmware_buffer = NULL;

    printf("[OTA] 重启后生效...\n");
    return CTRL_OK;
}

/* ============ 取消升级 ============ */
ctrl_status_t ota_cancel(void)
{
    ota_state = OTA_FAILED;
    if (firmware_buffer) {
        free(firmware_buffer);
        firmware_buffer = NULL;
    }
    bytes_written = 0;
    blocks_received = 0;
    printf("[OTA] 升级已取消\n");
    return CTRL_OK;
}

/* ============ 回滚 ============ */
ctrl_status_t ota_rollback(void)
{
    if (!backup_available) {
        printf("[OTA] 没有可用的备份版本\n");
        return CTRL_ERROR;
    }

    printf("[OTA] 回滚到上一版本 v%u.%u.%u\n",
           backup_firmware.version_major,
           backup_firmware.version_minor,
           backup_firmware.version_patch);

    /* 从备份区恢复固件 */
    // flash_copy(BACKUP_PARTITION, APP_PARTITION, ...);

    printf("[OTA] 回滚完成，重启中...\n");
    return CTRL_OK;
}

/* ============ 获取状态 ============ */
ota_state_t ota_get_state(void)
{
    return ota_state;
}

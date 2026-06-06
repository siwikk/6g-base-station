#include "core/bs_config.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ============ 默认配置 ============ */
static const bs_config_t default_config = {
    .frequency_mhz  = 7125,
    .tx_power_dbm   = 30,
    .bandwidth_mhz  = 400,
    .mimo_layers    = 64,
    .tdd_dl_ratio   = 7,
    .cell_id        = 1,
    .plmn           = "46001",
    .slice_enabled  = {true, false, true},
    .slice_types    = {SLICE_eMBB, SLICE_uRLLC, SLICE_mMTC},
    .config_version = 1,
    .crc32          = 0
};

/* ============ 当前配置（内存镜像） ============ */
static bs_config_t current_config;
static bool config_loaded = false;

/* ============ 预置模板 ============ */
static const config_template_t templates[] = {
    {
        .name = "城市密集覆盖",
        .scenario = "URBAN",
        .config = {
            .frequency_mhz = 7125, .tx_power_dbm = 37, .bandwidth_mhz = 400,
            .mimo_layers = 64, .tdd_dl_ratio = 7, .cell_id = 1,
            .plmn = "46001", .config_version = 1
        }
    },
    {
        .name = "高速公路覆盖",
        .scenario = "HIGHWAY",
        .config = {
            .frequency_mhz = 7125, .tx_power_dbm = 43, .bandwidth_mhz = 200,
            .mimo_layers = 32, .tdd_dl_ratio = 8, .cell_id = 1,
            .plmn = "46001", .config_version = 1
        }
    },
    {
        .name = "应急通信保障",
        .scenario = "EMERGENCY",
        .config = {
            .frequency_mhz = 7125, .tx_power_dbm = 46, .bandwidth_mhz = 100,
            .mimo_layers = 16, .tdd_dl_ratio = 5, .cell_id = 1,
            .plmn = "46001", .config_version = 1
        }
    }
};
#define TEMPLATE_COUNT (sizeof(templates) / sizeof(templates[0]))

/* ============ CRC32 计算 ============ */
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
ctrl_status_t config_init(void)
{
    memcpy(&current_config, &default_config, sizeof(bs_config_t));
    /* 计算并写入正确的CRC */
    current_config.crc32 = calc_crc32((uint8_t*)&current_config, sizeof(bs_config_t) - sizeof(uint32_t));
    config_loaded = true;
    printf("[CFG] 配置管理初始化完成 (CRC=0x%08X)\n", current_config.crc32);
    return CTRL_OK;
}

ctrl_status_t config_deinit(void)
{
    config_loaded = false;
    return CTRL_OK;
}

/* ============ 加载配置 ============ */
ctrl_status_t config_load(bs_config_t *cfg)
{
    if (!config_loaded) return CTRL_NOT_INITIALIZED;
    if (!cfg) return CTRL_INVALID_PARAM;

    /* 模拟从Flash读取 */
    memcpy(cfg, &current_config, sizeof(bs_config_t));

    /* CRC校验 */
    uint32_t calc = calc_crc32((uint8_t*)cfg, sizeof(bs_config_t) - sizeof(uint32_t));
    if (calc != cfg->crc32) {
        printf("[CFG] 配置CRC校验失败，使用默认配置\n");
        memcpy(cfg, &default_config, sizeof(bs_config_t));
        return CTRL_ERROR;
    }

    printf("[CFG] 配置加载成功 (v%u)\n", cfg->config_version);
    return CTRL_OK;
}

/* ============ 保存配置 ============ */
ctrl_status_t config_save(const bs_config_t *cfg)
{
    if (!config_loaded) return CTRL_NOT_INITIALIZED;
    if (!cfg) return CTRL_INVALID_PARAM;

    bs_config_t save_cfg = *cfg;
    save_cfg.config_version++;
    save_cfg.crc32 = calc_crc32((uint8_t*)&save_cfg, sizeof(bs_config_t) - sizeof(uint32_t));

    /* 模拟写入Flash */
    memcpy(&current_config, &save_cfg, sizeof(bs_config_t));

    printf("[CFG] 配置已保存 (v%u, CRC=0x%08X)\n",
           save_cfg.config_version, save_cfg.crc32);
    return CTRL_OK;
}

/* ============ 校验配置 ============ */
ctrl_status_t config_validate(const bs_config_t *cfg)
{
    if (!cfg) return CTRL_INVALID_PARAM;

    if (cfg->frequency_mhz < CFG_FREQ_MIN_MHZ || cfg->frequency_mhz > CFG_FREQ_MAX_MHZ) {
        printf("[CFG] 频点 %u MHz 超出范围\n", cfg->frequency_mhz);
        return CTRL_INVALID_PARAM;
    }
    if (cfg->tx_power_dbm < CFG_POWER_MIN_DBM || cfg->tx_power_dbm > CFG_POWER_MAX_DBM) {
        printf("[CFG] 功率 %d dBm 超出范围\n", cfg->tx_power_dbm);
        return CTRL_INVALID_PARAM;
    }
    if (cfg->bandwidth_mhz < CFG_BW_MIN_MHZ || cfg->bandwidth_mhz > CFG_BW_MAX_MHZ) {
        return CTRL_INVALID_PARAM;
    }
    if (cfg->mimo_layers < CFG_MIMO_MIN || cfg->mimo_layers > CFG_MIMO_MAX) {
        return CTRL_INVALID_PARAM;
    }

    return CTRL_OK;
}

/* ============ 应用配置到硬件 ============ */
ctrl_status_t config_apply(const bs_config_t *cfg)
{
    ctrl_status_t ret = config_validate(cfg);
    if (ret != CTRL_OK) return ret;

    printf("[CFG] 应用配置到硬件: %u MHz, %d dBm, %u MHz BW, %u MIMO\n",
           cfg->frequency_mhz, cfg->tx_power_dbm,
           cfg->bandwidth_mhz, cfg->mimo_layers);

    /* 此处调用 HAL 接口设置射频参数 */
    // rf_set_frequency(cfg->frequency_mhz);
    // rf_set_tx_power(cfg->tx_power_dbm);
    // rf_set_params(...);

    return CTRL_OK;
}

/* ============ 获取默认配置 ============ */
const bs_config_t* config_get_default(void)
{
    return &default_config;
}

/* ============ 加载模板 ============ */
ctrl_status_t config_load_template(const char *name, bs_config_t *cfg)
{
    if (!name || !cfg) return CTRL_INVALID_PARAM;

    for (size_t i = 0; i < TEMPLATE_COUNT; i++) {
        if (strcmp(templates[i].name, name) == 0) {
            memcpy(cfg, &templates[i].config, sizeof(bs_config_t));
            printf("[CFG] 加载模板 '%s' 成功\n", name);
            return CTRL_OK;
        }
    }

    printf("[CFG] 未找到模板 '%s'\n", name);
    return CTRL_ERROR;
}

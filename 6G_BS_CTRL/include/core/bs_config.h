#ifndef BS_CONFIG_H
#define BS_CONFIG_H

#include "core/ctrl_common.h"

/* ============ 配置参数范围 ============ */
#define CFG_FREQ_MIN_MHZ        7000
#define CFG_FREQ_MAX_MHZ        8000
#define CFG_POWER_MIN_DBM       20
#define CFG_POWER_MAX_DBM       46
#define CFG_BW_MIN_MHZ          100
#define CFG_BW_MAX_MHZ          800
#define CFG_MIMO_MIN            1
#define CFG_MIMO_MAX            64
#define CFG_SLICE_MAX_COUNT     8

/* ============ 网络切片类型 ============ */
typedef enum {
    SLICE_eMBB,     /* 增强移动宽带 */
    SLICE_uRLLC,    /* 超可靠低延迟 */
    SLICE_mMTC      /* 海量机器类通信 */
} slice_type_t;

/* ============ 基站配置 ============ */
typedef struct {
    uint32_t    frequency_mhz;      /* 中心频点 */
    int32_t     tx_power_dbm;       /* 发射功率 */
    uint32_t    bandwidth_mhz;      /* 带宽 */
    uint32_t    mimo_layers;        /* MIMO层数 */
    uint8_t     tdd_dl_ratio;       /* TDD下行比例 (0-10) */
    uint8_t     cell_id;            /* 小区ID */
    char        plmn[16];           /* 公共陆地移动网络 */
    bool        slice_enabled[CFG_SLICE_MAX_COUNT];
    slice_type_t slice_types[CFG_SLICE_MAX_COUNT];
    uint32_t    config_version;     /* 配置版本号 */
    uint32_t    crc32;              /* 配置校验值 */
} bs_config_t;

/* ============ 配置模板 ============ */
typedef struct {
    const char *name;
    const char *scenario;
    bs_config_t config;
} config_template_t;

/* ============ API ============ */
ctrl_status_t config_init(void);
ctrl_status_t config_deinit(void);

/**
 * @brief 加载当前配置（从Flash）
 */
ctrl_status_t config_load(bs_config_t *cfg);

/**
 * @brief 保存配置到Flash
 */
ctrl_status_t config_save(const bs_config_t *cfg);

/**
 * @brief 校验配置参数合法性
 */
ctrl_status_t config_validate(const bs_config_t *cfg);

/**
 * @brief 应用配置到硬件（调用HAL接口）
 */
ctrl_status_t config_apply(const bs_config_t *cfg);

/**
 * @brief 获取默认配置
 */
const bs_config_t* config_get_default(void);

/**
 * @brief 加载预置模板
 * @param name 模板名称
 */
ctrl_status_t config_load_template(const char *name, bs_config_t *cfg);

#endif

#ifndef HAL_SCHEDULER_H
#define HAL_SCHEDULER_H

#include "hal/hal_common.h"

/* ============ 调度器配置 ============ */
#define SCHEDULER_TASK_COUNT   8
#define SCHEDULER_TICK_MS      10   /* 调度周期 10ms */

/* ============ 任务类型 ============ */
typedef enum {
    TASK_ONESHOT,       /* 单次执行 */
    TASK_PERIODIC,      /* 周期执行 */
    TASK_CONTINUOUS     /* 持续执行 */
} task_type_t;

/* ============ 任务描述符 ============ */
typedef struct {
    const char    *name;
    task_type_t    type;
    uint32_t       interval_ms;     /* 周期任务间隔 */
    uint32_t       elapsed_ms;      /* 已过时间 */
    hal_status_t (*func)(void);     /* 任务函数 */
    bool           enabled;
} scheduler_task_t;

/* ============ API ============ */

/**
 * @brief 初始化调度器
 */
void scheduler_init(void);

/**
 * @brief 注册任务
 * @param task 任务描述符
 * @return 任务ID (0 ~ SCHEDULER_TASK_COUNT-1), -1=失败
 */
int scheduler_register_task(const scheduler_task_t *task);

/**
 * @brief 启动调度器主循环
 */
void scheduler_run(void);

/**
 * @brief 停止调度器
 */
void scheduler_stop(void);

#endif /* HAL_SCHEDULER_H */

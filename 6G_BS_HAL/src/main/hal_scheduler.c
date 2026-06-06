#include "main/hal_scheduler.h"
#include "hal/hal_manager.h"
#include <stdio.h>
#include <string.h>

/* ============ 内部变量 ============ */
static scheduler_task_t tasks[SCHEDULER_TASK_COUNT];
static int task_count = 0;
static volatile bool scheduler_running = false;

/* ============ 初始化 ============ */
void scheduler_init(void)
{
    memset(tasks, 0, sizeof(tasks));
    task_count = 0;
    scheduler_running = false;
    printf("[SCHED] 调度器初始化完成 (周期=%dms)\n", SCHEDULER_TICK_MS);
}

/* ============ 注册任务 ============ */
int scheduler_register_task(const scheduler_task_t *task)
{
    if (task_count >= SCHEDULER_TASK_COUNT) {
        printf("[SCHED] 任务注册失败: 任务表已满\n");
        return -1;
    }

    tasks[task_count] = *task;
    tasks[task_count].elapsed_ms = 0;
    printf("[SCHED] 注册任务[%d]: %s, 间隔=%ums\n",
           task_count, task->name, task->interval_ms);
    return task_count++;
}

/* ============ 主循环 ============ */
void scheduler_run(void)
{
    scheduler_running = true;

    while (scheduler_running) {
        /* 遍历所有任务 */
        for (int i = 0; i < task_count; i++) {
            if (!tasks[i].enabled) continue;

            tasks[i].elapsed_ms += SCHEDULER_TICK_MS;

            bool should_run = false;

            switch (tasks[i].type) {
            case TASK_ONESHOT:
                if (tasks[i].elapsed_ms >= tasks[i].interval_ms) {
                    should_run = true;
                    tasks[i].enabled = false;  /* 执行后禁用 */
                }
                break;

            case TASK_PERIODIC:
                if (tasks[i].elapsed_ms >= tasks[i].interval_ms) {
                    should_run = true;
                    tasks[i].elapsed_ms = 0;
                }
                break;

            case TASK_CONTINUOUS:
                should_run = true;
                break;
            }

            if (should_run) {
                hal_status_t ret = tasks[i].func();
                if (ret != HAL_OK) {
                    printf("[SCHED] 任务[%s]执行失败: %d\n", tasks[i].name, ret);
                }
            }
        }

        /* 10ms 心跳 */
        // delay_ms(SCHEDULER_TICK_MS);
    }

    printf("[SCHED] 调度器已停止\n");
}

/* ============ 停止 ============ */
void scheduler_stop(void)
{
    scheduler_running = false;
}

/**
 * 手持6G通讯车载移动基站机器控制系统
 * 基站核心控制模块 - 主程序
 */

#include "core/ctrl_manager.h"
#include <stdio.h>
#include <signal.h>

static volatile bool keep_running = true;

void signal_handler(int sig)
{
    (void)sig;
    printf("\n[MAIN] 收到退出信号\n");
    keep_running = false;
}

int main(void)
{
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    printf("\n");
    printf("========================================\n");
    printf(" 手持6G通讯车载移动基站 - 核心控制\n");
    printf(" Version 1.0.0\n");
    printf("========================================\n\n");

    /* 初始化所有核心模块 */
    if (ctrl_init_all() != CTRL_OK) {
        printf("[MAIN] 核心模块初始化失败!\n");
        return -1;
    }

    /* 执行自检 */
    ctrl_self_test();

    printf("\n[MAIN] 系统运行中，按 Ctrl+C 停止\n\n");

    /* 主循环 */
    tick_counter = 0;
    int tick = 0;
    while (keep_running) {
        tick++;
        tick_counter++;

        /* 每5秒打印状态摘要 */
        if (tick % 5 == 0) {
            ctrl_system_status_t status;
            ctrl_get_status(&status);
            printf("[MAIN] 状态: %s | 运行: %us | 用户: %u | CPU: %.1f%%\n",
                   bs_state_name(status.bs_state),
                   status.uptime_seconds,
                   status.connected_users,
                   status.cpu_usage);
        }

        // delay_ms(1000);  /* 实际运行时取消注释 */
    }

    ctrl_deinit_all();
    printf("[MAIN] 系统已安全关闭\n");
    return 0;
}

#include "core/bs_state.h"
#include <stdio.h>
#include <string.h>

/* ============ 内部变量 ============ */
static fsm_context_t fsm;
static state_change_callback_t state_callback = NULL;

/* ============ 状态名称表 ============ */
static const char *state_names[BS_STATE_COUNT] = {
    "POWER_OFF", "INIT", "SELF_TEST", "STANDBY",
    "ACTIVE", "SLEEP", "ALARM", "SHUTDOWN"
};

const char* bs_state_name(bs_state_t state)
{
    if (state >= BS_STATE_COUNT) return "UNKNOWN";
    return state_names[state];
}

/* ============ 状态转移动作 ============ */

static ctrl_status_t action_power_on(void)
{
    printf("[FSM] 上电，开始初始化...\n");
    return CTRL_OK;
}

static ctrl_status_t action_enter_standby(void)
{
    printf("[FSM] 自检通过，进入待机状态\n");
    return CTRL_OK;
}

static ctrl_status_t action_enter_active(void)
{
    printf("[FSM] 基站启动运行\n");
    return CTRL_OK;
}

static ctrl_status_t action_enter_sleep(void)
{
    printf("[FSM] 基站进入休眠\n");
    return CTRL_OK;
}

static ctrl_status_t action_enter_alarm(void)
{
    printf("[FSM] 基站进入告警状态\n");
    return CTRL_OK;
}

static ctrl_status_t action_enter_shutdown(void)
{
    printf("[FSM] 基站关机中...\n");
    return CTRL_OK;
}

static ctrl_status_t action_self_test_fail(void)
{
    printf("[FSM] 自检失败!\n");
    return CTRL_OK;
}

/* ============ 状态转移表 ============ */
static const state_transition_t transition_table[] = {
    /* 当前状态       事件                  下一状态      动作 */
    { BS_STATE_POWER_OFF,  EVENT_POWER_ON,        BS_STATE_INIT,       action_power_on },
    { BS_STATE_INIT,       EVENT_SELF_TEST_PASS,  BS_STATE_SELF_TEST,  NULL },
    { BS_STATE_SELF_TEST,  EVENT_SELF_TEST_PASS,  BS_STATE_STANDBY,    action_enter_standby },
    { BS_STATE_SELF_TEST,  EVENT_SELF_TEST_FAIL,  BS_STATE_ALARM,      action_self_test_fail },
    { BS_STATE_STANDBY,    EVENT_START,            BS_STATE_ACTIVE,     action_enter_active },
    { BS_STATE_ACTIVE,     EVENT_STOP,             BS_STATE_STANDBY,    NULL },
    { BS_STATE_ACTIVE,     EVENT_SLEEP,            BS_STATE_SLEEP,      action_enter_sleep },
    { BS_STATE_SLEEP,      EVENT_WAKEUP,           BS_STATE_ACTIVE,     action_enter_active },
    { BS_STATE_ACTIVE,     EVENT_ALARM_TRIGGER,    BS_STATE_ALARM,      action_enter_alarm },
    { BS_STATE_STANDBY,    EVENT_ALARM_TRIGGER,    BS_STATE_ALARM,      action_enter_alarm },
    { BS_STATE_SLEEP,      EVENT_ALARM_TRIGGER,    BS_STATE_ALARM,      action_enter_alarm },
    { BS_STATE_ALARM,      EVENT_ALARM_CLEAR,      BS_STATE_STANDBY,    NULL },
    { BS_STATE_ALARM,      EVENT_FAULT_RECOVER,    BS_STATE_STANDBY,    NULL },
    { BS_STATE_ACTIVE,     EVENT_REMOTE_SHUTDOWN,  BS_STATE_SHUTDOWN,   action_enter_shutdown },
    { BS_STATE_STANDBY,    EVENT_REMOTE_SHUTDOWN,  BS_STATE_SHUTDOWN,   action_enter_shutdown },
    { BS_STATE_SLEEP,      EVENT_REMOTE_SHUTDOWN,  BS_STATE_SHUTDOWN,   action_enter_shutdown },
    { BS_STATE_ALARM,      EVENT_REMOTE_SHUTDOWN,  BS_STATE_SHUTDOWN,   action_enter_shutdown },
    { BS_STATE_SHUTDOWN,   EVENT_POWER_ON,         BS_STATE_INIT,       action_power_on },
};

#define TRANS_TABLE_SIZE (sizeof(transition_table) / sizeof(transition_table[0]))

/* ============ 初始化 ============ */
ctrl_status_t fsm_init(void)
{
    memset(&fsm, 0, sizeof(fsm));
    fsm.current_state = BS_STATE_POWER_OFF;
    fsm.previous_state = BS_STATE_POWER_OFF;
    fsm.initialized = true;
    printf("[FSM] 状态机初始化完成，当前状态: %s\n", bs_state_name(fsm.current_state));
    return CTRL_OK;
}

ctrl_status_t fsm_deinit(void)
{
    fsm.initialized = false;
    return CTRL_OK;
}

/* ============ 发送事件 ============ */
ctrl_status_t fsm_send_event(bs_event_t event)
{
    if (!fsm.initialized) return CTRL_NOT_INITIALIZED;
    if (event >= EVENT_COUNT) return CTRL_INVALID_PARAM;

    bs_state_t current = fsm.current_state;

    /* 查表找转移 */
    for (size_t i = 0; i < TRANS_TABLE_SIZE; i++) {
        if (transition_table[i].current_state == current &&
            transition_table[i].event == event) {

            bs_state_t next = transition_table[i].next_state;
            printf("[FSM] %s --[%d]--> %s\n",
                   bs_state_name(current), event, bs_state_name(next));

            /* 执行动作 */
            if (transition_table[i].action) {
                ctrl_status_t ret = transition_table[i].action();
                if (ret != CTRL_OK) return ret;
            }

            /* 更新状态 */
            fsm.previous_state = current;
            fsm.current_state = next;
            fsm.state_enter_time_ms = 0;

            /* 回调通知 */
            if (state_callback) {
                state_callback(current, next);
            }

            return CTRL_OK;
        }
    }

    printf("[FSM] 无转移规则: %s --[%d]--> ?\n", bs_state_name(current), event);
    return CTRL_ERROR;
}

/* ============ 获取状态 ============ */
bs_state_t fsm_get_current_state(void)
{
    return fsm.current_state;
}

const char* fsm_get_state_name(void)
{
    return bs_state_name(fsm.current_state);
}

uint32_t fsm_get_uptime_ms(void)
{
    return fsm.uptime_ms;
}

void fsm_set_state_callback(state_change_callback_t cb)
{
    state_callback = cb;
}

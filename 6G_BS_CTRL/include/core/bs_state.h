#ifndef BS_STATE_H
#define BS_STATE_H

#include "core/ctrl_common.h"

/* ============ 基站状态枚举 ============ */
typedef enum {
    BS_STATE_POWER_OFF,         /* 断电 */
    BS_STATE_INIT,              /* 上电初始化 */
    BS_STATE_SELF_TEST,         /* 自检 */
    BS_STATE_STANDBY,           /* 待机 */
    BS_STATE_ACTIVE,            /* 运行中 */
    BS_STATE_SLEEP,             /* 休眠 */
    BS_STATE_ALARM,             /* 告警 */
    BS_STATE_SHUTDOWN,          /* 关机中 */
    BS_STATE_COUNT
} bs_state_t;

/* ============ 状态名称 ============ */
extern const char* bs_state_name(bs_state_t state);

/* ============ 事件枚举 ============ */
typedef enum {
    EVENT_POWER_ON,
    EVENT_SELF_TEST_PASS,
    EVENT_SELF_TEST_FAIL,
    EVENT_START,
    EVENT_STOP,
    EVENT_SLEEP,
    EVENT_WAKEUP,
    EVENT_ALARM_TRIGGER,
    EVENT_ALARM_CLEAR,
    EVENT_REMOTE_SHUTDOWN,
    EVENT_FAULT_RECOVER,
    EVENT_COUNT
} bs_event_t;

/* ============ 状态转移表项 ============ */
typedef struct {
    bs_state_t  current_state;
    bs_event_t  event;
    bs_state_t  next_state;
    ctrl_status_t (*action)(void);  /* 转移时执行的动作 */
} state_transition_t;

/* ============ 状态机上下文 ============ */
typedef struct {
    bs_state_t  current_state;
    bs_state_t  previous_state;
    uint32_t    state_enter_time_ms;  /* 进入当前状态的时间戳 */
    uint32_t    alarm_count;          /* 告警次数 */
    uint32_t    uptime_ms;            /* 总运行时间 */
    bool        initialized;
} fsm_context_t;

/* ============ 回调 ============ */
typedef void (*state_change_callback_t)(bs_state_t old_state, bs_state_t new_state);

/* ============ API ============ */
ctrl_status_t fsm_init(void);
ctrl_status_t fsm_deinit(void);
ctrl_status_t fsm_send_event(bs_event_t event);
bs_state_t    fsm_get_current_state(void);
const char*   fsm_get_state_name(void);
uint32_t      fsm_get_uptime_ms(void);
void          fsm_set_state_callback(state_change_callback_t cb);

#endif

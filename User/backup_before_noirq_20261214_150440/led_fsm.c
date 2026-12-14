#include "led_fsm.h"
#include "led.h"
#include "delay.h"

/* 状态：停止、红、绿、蓝、白 */
typedef enum
{
    LED_FSM_STATE_IDLE = 0,
    LED_FSM_STATE_RED,
    LED_FSM_STATE_GREEN,
    LED_FSM_STATE_BLUE,
    LED_FSM_STATE_WHITE
} LedFsmState;

static LedFsmState s_state = LED_FSM_STATE_IDLE;
static uint32_t s_last_tick = 0U;

void LEDFSM_Init(void)
{
    LED_Off();
    s_state = LED_FSM_STATE_IDLE;
    s_last_tick = Delay_GetTick();
}

void LEDFSM_Start(void)
{
    LED_Red();
    s_state = LED_FSM_STATE_RED;
    s_last_tick = Delay_GetTick();
}

void LEDFSM_Stop(void)
{
    LED_Off();
    s_state = LED_FSM_STATE_IDLE;
}

/*
 * 非阻塞状态机：
 *   红色 500 ms -> 绿色 500 ms -> 蓝色 500 ms -> 白色保持。
 *   白色是最终状态，不会自己熄灭；重新调用 LEDFSM_Start() 可再播放一轮。
 */
void LEDFSM_Task(void)
{
    uint32_t now;
    uint32_t elapsed;

    if (s_state == LED_FSM_STATE_IDLE)
    {
        return;
    }

    if (s_state == LED_FSM_STATE_WHITE)
    {
        return;                              /* 已经变白，保持 */
    }

    now = Delay_GetTick();
    elapsed = (uint32_t)(now - s_last_tick);

    if (elapsed < LED_STEP_MS)
    {
        return;
    }

    switch (s_state)
    {
    case LED_FSM_STATE_RED:
        LED_Green();
        s_state = LED_FSM_STATE_GREEN;
        break;

    case LED_FSM_STATE_GREEN:
        LED_Blue();
        s_state = LED_FSM_STATE_BLUE;
        break;

    case LED_FSM_STATE_BLUE:
        LED_White();
        s_state = LED_FSM_STATE_WHITE;
        break;

    default:
        LEDFSM_Stop();
        return;
    }

    s_last_tick = now;
}

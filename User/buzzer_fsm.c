#include "buzzer_fsm.h"
#include "buzzer.h"
#include "delay.h"

/* 节奏表中的一步：响 on_ms，停 off_ms，单位都是 ms */
typedef struct
{
    uint32_t on_ms;
    uint32_t off_ms;
} BuzzerStep;

/*
 * 节奏表：
 *   第 1 声：响 400 ms，停 500 ms
 *   第 2 声：响 400 ms，停 500 ms
 *   第 3 声：响 800 ms，停 3000 ms
 * 播完第 3 声后，回到第 1 声循环。
 */
static const BuzzerStep s_pattern[] =
{
//    /* ===== 我 = 2053 ===== */
//    /* 2 = ..--- */
//    {100U, 100U}, {100U, 100U}, {300U, 100U},
//    {300U, 100U}, {300U, 300U},
//    /* 0 = ----- */
//    {300U, 100U}, {300U, 100U}, {300U, 100U},
//    {300U, 100U}, {300U, 300U},
//    /* 5 = ..... */
//    {100U, 100U}, {100U, 100U}, {100U, 100U},
//    {100U, 100U}, {100U, 300U},
//    /* 3 = ...-- */
//    {100U, 100U}, {100U, 100U}, {100U, 100U},
//    {300U, 100U}, {300U, 700U},

//    /* ===== 想 = 1927 ===== */
//    /* 1 = .---- */
//    {100U, 100U}, {300U, 100U}, {300U, 100U},
//    {300U, 100U}, {300U, 300U},
//    /* 9 = ----. */
//    {300U, 100U}, {300U, 100U}, {300U, 100U},
//    {300U, 100U}, {100U, 300U},
//    /* 2 = ..--- */
//    {100U, 100U}, {100U, 100U}, {300U, 100U},
//    {300U, 100U}, {300U, 300U},
//    /* 7 = --... */
//    {300U, 100U}, {300U, 100U}, {100U, 100U},
//    {100U, 100U}, {100U, 700U},

//    /* ===== 下 = 0007 ===== */
//    /* 0 = ----- */
//    {300U, 100U}, {300U, 100U}, {300U, 100U},
//    {300U, 100U}, {300U, 300U},
//    /* 0 = ----- */
//    {300U, 100U}, {300U, 100U}, {300U, 100U},
//    {300U, 100U}, {300U, 300U},
//    /* 0 = ----- */
//    {300U, 100U}, {300U, 100U}, {300U, 100U},
//    {300U, 100U}, {300U, 300U},
//    /* 7 = --... */
//    {300U, 100U}, {300U, 100U}, {100U, 100U},
//    {100U, 100U}, {100U, 700U},

//    /* ===== 课 = 6143 ===== */
//    /* 6 = -.... */
//    {300U, 100U}, {100U, 100U}, {100U, 100U},
//    {100U, 100U}, {100U, 300U},
//    /* 1 = .---- */
//    {100U, 100U}, {300U, 100U}, {300U, 100U},
//    {300U, 100U}, {300U, 300U},
//    /* 4 = ....- */
//    {100U, 100U}, {100U, 100U}, {100U, 100U},
//    {100U, 100U}, {300U, 300U},
//    /* 3 = ...-- */
//    {100U, 100U}, {100U, 100U}, {100U, 100U},
//    {300U, 100U}, {300U, 700U}
//			{100U,100U},{100U,100U},{100U,100U},
//			{300U,100U},{300U,100U},{300U,100U},
//			{100U,100U},{100U,100U},{100U,1000U}
			{100U,100U}

};

#define BUZZER_PATTERN_COUNT   (sizeof(s_pattern) / sizeof(s_pattern[0]))

/* 蜂鸣器的三个状态：停止、正在响、正在停 */
typedef enum
{
    BUZZER_FSM_STATE_IDLE = 0,
    BUZZER_FSM_STATE_ON,
    BUZZER_FSM_STATE_OFF
} BuzzerFsmState;

static BuzzerFsmState s_state = BUZZER_FSM_STATE_IDLE;
static uint32_t s_index = 0U;             /* 当前播放到节奏表第几步 */
static uint32_t s_last_tick = 0U;         /* 进入当前状态时的 tick */

void BuzzerFSM_Init(void)
{
    Buzzer_Off();
    s_state = BUZZER_FSM_STATE_IDLE;
    s_index = 0U;
    s_last_tick = Delay_GetTick();
}

void BuzzerFSM_Start(void)
{
    s_index = 0U;
    Buzzer_On();
    s_state = BUZZER_FSM_STATE_ON;
    s_last_tick = Delay_GetTick();
}

void BuzzerFSM_Stop(void)
{
    Buzzer_Off();
    s_state = BUZZER_FSM_STATE_IDLE;
}

/*
 * 非阻塞状态机：
 *   调用一次只检查“当前状态过了多久”，时间没到就立即返回。
 *   主循环可以继续做按键、显示、串口等其他事情。
 */
void BuzzerFSM_Task(void)
{
    uint32_t now;
    uint32_t elapsed;

    if (s_state == BUZZER_FSM_STATE_IDLE)
    {
        return;                              /* 已停止，不参与计时 */
    }

    now = Delay_GetTick();
    elapsed = (uint32_t)(now - s_last_tick);

    switch (s_state)
    {
    case BUZZER_FSM_STATE_ON:                /* 正在响 */
        if (elapsed >= s_pattern[s_index].on_ms)
        {
            Buzzer_Off();                    /* 响够了，关掉 */
            s_state = BUZZER_FSM_STATE_OFF;
            s_last_tick = now;
        }
        break;

    case BUZZER_FSM_STATE_OFF:               /* 正在停 */
        if (elapsed >= s_pattern[s_index].off_ms)
        {
            s_index++;                       /* 进入节奏表的下一步 */

            if (s_index >= BUZZER_PATTERN_COUNT)
            {
                s_index = 0U;                /* 播完一轮，回到第一声 */
            }

            Buzzer_On();                     /* 停够了，再响 */
            s_state = BUZZER_FSM_STATE_ON;
            s_last_tick = now;
        }
        break;

    default:                                 /* 异常时回到停止状态 */
        BuzzerFSM_Stop();
        break;
    }
}

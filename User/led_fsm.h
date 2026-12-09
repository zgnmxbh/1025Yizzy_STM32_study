#ifndef __LED_FSM_H
#define __LED_FSM_H

#include "stm32f10x.h"

/* 每种颜色单独显示的时间，单位 ms */
#define LED_STEP_MS     500U

/*
 * 初始化状态机。
 * 调用前必须先执行 LED_Init()，因为这里会调用 LED_Off()。
 */
void LEDFSM_Init(void);

/* 启动“红 -> 绿 -> 蓝 -> 白”序列 */
void LEDFSM_Start(void);

/* 停止并熄灭 */
void LEDFSM_Stop(void);

/* 状态机任务，必须在主循环里反复调用 */
void LEDFSM_Task(void);

#endif /* __LED_FSM_H */

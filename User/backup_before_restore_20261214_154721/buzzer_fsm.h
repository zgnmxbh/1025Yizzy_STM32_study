#ifndef __BUZZER_FSM_H
#define __BUZZER_FSM_H

#include "stm32f10x.h"

/*
 * 状态机层：按照节奏表控制“响多久、停多久、什么时候切换”。
 * 节奏表在 buzzer_fsm.c 的 s_pattern[] 中。
 */

/*
 * 初始化状态机。
 * 调用前必须先执行 Buzzer_Init()，因为这里会调用 Buzzer_Off()。
 */
void BuzzerFSM_Init(void);

/* 从节奏表第一声开始播放 */
void BuzzerFSM_Start(void);

/* 停止，并保持静音 */
void BuzzerFSM_Stop(void);

/* 状态机任务，必须在主循环里反复调用 */
void BuzzerFSM_Task(void);

#endif /* __BUZZER_FSM_H */

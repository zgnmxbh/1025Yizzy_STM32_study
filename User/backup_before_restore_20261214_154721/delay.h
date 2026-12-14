#ifndef __DELAY_H
#define __DELAY_H

#include "stm32f10x.h"

/*
 * 非中断 1 ms 时基。
 * SysTick 只作为计数器运行，不开启 SysTick 中断。
 */
void Delay_Init(void);

/*
 * 阻塞式延时，单位 ms。
 * Delay_a(100) 表示等待 100 ms。
 * 注意：状态机内部不要调用它，否则会卡住 CPU。
 */
void Delay_a(uint32_t ms);

/*
 * 读取开机以来的毫秒数。
 * 每次调用都会主动查询 SysTick，因此主循环必须频繁调用。
 */
uint32_t Delay_GetTick(void);

#endif /* __DELAY_H */

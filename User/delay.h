#ifndef __DELAY_H
#define __DELAY_H

#include "stm32f10x.h"

/* 初始化 SysTick，建立 1 ms 时基 */
void Delay_Init(void);

/*
 * 阻塞式延时，单位 ms。
 * Delay_a(100) 表示等待 100 ms。
 * 注意：状态机内部不要调用它，否则会卡住 CPU。
 */
void Delay_a(uint32_t ms);

/* 微秒级阻塞延时，用于 DHT11 单总线时序 */
void Delay_us(uint32_t us);

/* 读取开机以来的毫秒数，状态机用它做非阻塞计时 */
uint32_t Delay_GetTick(void);

#endif /* __DELAY_H */

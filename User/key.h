#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/*
 * 野火 F103 指南者按键（原理图第 2 页）：
 *   K1 = PA0，K2 = PC13。
 * 按下时接 3V3，外部 4.7K 下拉，所以按下为高电平、松开为低电平。
 */
#define KEY1_GPIO_PORT   GPIOA
#define KEY1_GPIO_PIN    GPIO_Pin_0

#define KEY2_GPIO_PORT   GPIOC
#define KEY2_GPIO_PIN    GPIO_Pin_13

/* Key_Scan() 的返回值，可以同时检测两个键 */
#define KEY_EVENT_NONE   0x00U
#define KEY_EVENT_K1     0x01U
#define KEY_EVENT_K2     0x02U

/* 消抖时间，单位 ms */
#define KEY_DEBOUNCE_MS  20U

/* 初始化 PA0、PC13 为下拉输入 */
void Key_Init(void);

/*
 * 非阻塞扫描，必须在主循环反复调用。
 * 只在“按下并稳定 20 ms”时返回一次事件，按住不会重复触发。
 */
uint8_t Key_Scan(void);

#endif /* __KEY_H */

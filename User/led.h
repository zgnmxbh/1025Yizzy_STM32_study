#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/*
 * 野火 F103 指南者 RGB 灯（原理图第 2 页）：
 *   3V3 -> 限流电阻 -> LED -> GPIO
 * 共阳极接法，GPIO 输出低电平时灯亮，输出高电平时灯灭。
 *
 *   PB5 = 红灯 R
 *   PB0 = 绿灯 G
 *   PB1 = 蓝灯 B
 */
#define LED_GPIO_PORT   GPIOB
#define LED_GPIO_CLK    RCC_APB2Periph_GPIOB

#define LED_R_PIN       GPIO_Pin_5
#define LED_G_PIN       GPIO_Pin_0
#define LED_B_PIN       GPIO_Pin_1

/* 初始化 PB5/PB0/PB1 为推挽输出，默认三色全灭 */
void LED_Init(void);

/* 三色全灭 */
void LED_Off(void);

/* 只亮红色 */
void LED_Red(void);

/* 只亮绿色 */
void LED_Green(void);

/* 只亮蓝色 */
void LED_Blue(void);

/* 三色全亮，混合成白色 */
void LED_White(void);

#endif /* __LED_H */


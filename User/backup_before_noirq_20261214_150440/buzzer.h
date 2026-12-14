#ifndef __BUZZER_H
#define __BUZZER_H

#include "stm32f10x.h"

/*
 * 硬件层：只负责 PA8 引脚和蜂鸣器开/关。
 * 不包含状态机、不包含延时，方便单独测试或被其他模块调用。
 *
 * 野火 F103 指南者原理图第 3 页：
 * PA8 -> R19 -> Q4 基极，Q4 集电极接蜂鸣器，蜂鸣器另一端接 3V3。
 * PA8 输出高电平时蜂鸣器响，输出低电平时停止。
 */
#define BUZZER_GPIO_PORT   GPIOA
#define BUZZER_GPIO_CLK    RCC_APB2Periph_GPIOA
#define BUZZER_GPIO_PIN    GPIO_Pin_8

/* PA8 初始化为推挽输出，并默认关闭蜂鸣器 */
void Buzzer_Init(void);

/* 打开蜂鸣器：PA8 = 高 */
void Buzzer_On(void);

/* 关闭蜂鸣器：PA8 = 低 */
void Buzzer_Off(void);

#endif /* __BUZZER_H */

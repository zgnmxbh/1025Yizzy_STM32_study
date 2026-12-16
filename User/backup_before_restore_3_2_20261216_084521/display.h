#ifndef __DISPLAY_H
#define __DISPLAY_H

#include "stm32f10x.h"

/* 初始化 5 寸 RA8875 屏幕并显示固定标签 */
void Display_Init(void);

/*
 * 在屏幕上显示 DHT11 温湿度。
 * valid 为 0 时显示 "--"（读取失败）。
 */
void Display_ShowDHT11(uint8_t temp, uint8_t humi, uint8_t valid);

#endif /* __DISPLAY_H */

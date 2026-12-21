#ifndef __TOUCH_H
#define __TOUCH_H

#include "stm32f10x.h"

/*
 * 野火 3.2 寸电阻触摸屏 XPT2046：
 *   DCLK  = PE0
 *   DIN   = PE2
 *   DOUT  = PE3
 *   CS#   = PD13
 *   PENIRQ= PE4
 *
 * 返回按钮编号：
 *   0 = 没有按下/不在按钮区域
 *   1 = 左下方“中文”按钮
 *   2 = 右下方“华氏”按钮
 */
void Touch_Init(void);
uint8_t Touch_GetPoint(uint16_t *raw_x, uint16_t *raw_y,
                       int32_t *x, int32_t *y);
uint8_t Touch_GetButton(void);

#endif /* __TOUCH_H */

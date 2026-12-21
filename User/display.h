#ifndef __DISPLAY_H
#define __DISPLAY_H

#include "stm32f10x.h"

#define DISPLAY_LANG_CN         0U
#define DISPLAY_LANG_EN         1U
#define DISPLAY_UNIT_C          0U
#define DISPLAY_UNIT_F          1U

/* 初始化 3.2 寸 ILI9341 屏幕 */
void Display_Init(void);

/* 清屏并绘制标题、标签和底部两个切换按钮 */
void Display_DrawFrame(uint8_t language, uint8_t unit);

/* 只刷新温度和湿度数值 */
void Display_DrawValues(uint8_t language, uint8_t unit,
                        uint8_t temp, uint8_t humi, uint8_t valid,
                        uint32_t steps);

#endif /* __DISPLAY_H */

#ifndef __DISPLAY_H
#define __DISPLAY_H

#include "stm32f10x.h"

#define DISPLAY_LANG_CN         0U
#define DISPLAY_LANG_EN         1U
#define DISPLAY_UNIT_C          0U
#define DISPLAY_UNIT_F          1U

#define DISPLAY_WIFI_BTN_X      152U
#define DISPLAY_WIFI_BTN_Y      8U
#define DISPLAY_WIFI_BTN_W      78U
#define DISPLAY_WIFI_BTN_H      30U
#define DISPLAY_UI_BTN_X        152U
#define DISPLAY_UI_BTN_Y        42U
#define DISPLAY_UI_BTN_W        78U
#define DISPLAY_UI_BTN_H        28U

/* 初始化 3.2 寸 ILI9341 屏幕 */
void Display_Init(void);

/* 清屏并绘制标题、标签和底部两个切换按钮 */
void Display_DrawFrame(uint8_t language, uint8_t unit);

/* 只刷新温度和湿度数值 */
void Display_DrawValues(uint8_t language, uint8_t unit,
                        uint8_t temp, uint8_t humi, uint8_t valid,
                        uint32_t steps);

/* 普通数据界面右上角的 WiFi 配置入口 */
void Display_DrawWiFiButton(uint8_t wifi_status);

/* 下载过界面包时，在普通界面的 WiFi 按钮下面显示 UI 入口 */
void Display_DrawUIButton(void);

/* 240x240 自定义界面下方的系统工具条：LOCAL / WiFi */
void Display_DrawCustomBar(uint8_t wifi_status);

#endif /* __DISPLAY_H */

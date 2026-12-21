#ifndef __UI_BUNDLE_H
#define __UI_BUNDLE_H

#include "stm32f10x.h"

void UIBundle_Init(void);

/* 处理 MQTT ui/notify。成功后保留旧界面，只有在校验全部通过后替换。 */
uint8_t UIBundle_HandleNotify(const char *json, uint16_t len);

uint8_t UIBundle_HasUI(void);
uint8_t UIBundle_TakeUpdated(void);
const char *UIBundle_GetVersion(void);

/* 在屏幕顶部 240x240 区域绘制当前界面包 */
void UIBundle_Draw(uint8_t temp, uint8_t humi, uint8_t valid, uint32_t steps);

#endif /* __UI_BUNDLE_H */

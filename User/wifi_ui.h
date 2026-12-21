#ifndef __WIFI_UI_H
#define __WIFI_UI_H

#include "stm32f10x.h"

typedef enum
{
    WIFI_UI_EVENT_NONE = 0,
    WIFI_UI_EVENT_REDRAW,
    WIFI_UI_EVENT_CONNECT,
    WIFI_UI_EVENT_BACK
} WiFiUI_Event;

void WiFiUI_Init(void);
void WiFiUI_Draw(uint8_t wifi_status);
WiFiUI_Event WiFiUI_HandleTouch(uint16_t x, uint16_t y);
const char *WiFiUI_GetSSID(void);
const char *WiFiUI_GetPassword(void);

#endif /* __WIFI_UI_H */

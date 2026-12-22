#ifndef __WIFI_UI_H
#define __WIFI_UI_H

#include "stm32f10x.h"

typedef enum
{
    WIFI_UI_EVENT_NONE = 0,
    WIFI_UI_EVENT_REDRAW,
    WIFI_UI_EVENT_CONNECT,
    WIFI_UI_EVENT_BACK,
    WIFI_UI_EVENT_SCAN
} WiFiUI_Event;

void WiFiUI_Init(void);
void WiFiUI_Draw(uint8_t wifi_status);
WiFiUI_Event WiFiUI_HandleTouch(uint16_t x, uint16_t y);
const char *WiFiUI_GetSSID(void);
const char *WiFiUI_GetPassword(void);

/* 扫描任务在 ESP8266_ScanWiFi() 返回后调用；ok=0 表示扫描命令失败。 */
void WiFiUI_ScanComplete(uint8_t ok);
uint8_t WiFiUI_TakeScanChanged(void);

#endif /* __WIFI_UI_H */

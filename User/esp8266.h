#ifndef __ESP8266_H
#define __ESP8266_H

#include "stm32f10x.h"

/* WiFi 状态，供显示任务查询 */
typedef enum
{
    WIFI_STATUS_INIT = 0,
    WIFI_STATUS_READY,
    WIFI_STATUS_CONNECTING,
    WIFI_STATUS_CONNECTED,
    WIFI_STATUS_FAILED,
    WIFI_STATUS_NO_ESP
} WiFiStatus;

/*
 * 板载 ESP8266：
 *   PB10 -> USART3_TX -> 经 JP5 跳帽到 URXD
 *   PB11 -> USART3_RX -> 经 JP5 跳帽到 UTXD
 *   PB8  -> CH_PD
 *   PB9  -> RST
 * 使用 AT 固件，串口 115200 8N1。
 */
uint8_t ESP8266_Init(void);
uint8_t ESP8266_Connect(const char *ssid, const char *password);
uint8_t ESP8266_IsJoined(void);

#endif /* __ESP8266_H */

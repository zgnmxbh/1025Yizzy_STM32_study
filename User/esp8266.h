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

/* AT+CWLAP 最近的扫描结果（按信号由强到弱，最多 8 个可见 SSID） */
#define ESP8266_SCAN_MAX        8U
typedef struct
{
    char ssid[33];
    int8_t rssi;
    uint8_t secure;
} WiFiScanResult;

/* 只能在 ESP8266 命令模式（不是 MQTT 透传模式）下调用。 */
uint8_t ESP8266_ScanWiFi(void);
uint8_t ESP8266_GetScanCount(void);
const WiFiScanResult *ESP8266_GetScanResult(uint8_t index);

/* 进入 ESP8266 透传 TCP 模式，之后 USART3 的数据就是 TCP 原始字节 */
uint8_t ESP8266_StartTransparentTCP(const char *host, uint16_t port);
void ESP8266_ExitTransparent(void);
void ESP8266_SendRaw(const uint8_t *data, uint16_t len);
uint16_t ESP8266_ReadRaw(uint8_t *data, uint16_t maxlen);
void ESP8266_FlushRaw(void);

#endif /* __ESP8266_H */

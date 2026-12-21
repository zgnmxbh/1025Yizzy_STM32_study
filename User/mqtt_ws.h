#ifndef __MQTT_WS_H
#define __MQTT_WS_H

#include "stm32f10x.h"

/* MQTT 3.1.1 over WebSocket (subprotocol mqtt) on the board's AT firmware.
 * The server's public ws:// debug endpoint is used because the 512 KB
 * ESP8266 AT firmware cannot run MQTT-over-TLS / MQTT AT commands. */
uint8_t MQTT_WS_Begin(void);
uint8_t MQTT_WS_Poll(uint32_t wait_ms);
uint8_t MQTT_WS_PublishTelemetry(const char *json);
void MQTT_WS_KeepAlive(void);
void MQTT_WS_Stop(void);
uint8_t MQTT_WS_IsReady(void);

#endif /* __MQTT_WS_H */

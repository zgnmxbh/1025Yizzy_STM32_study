#ifndef __MQTT_USER_CONFIG_H
#define __MQTT_USER_CONFIG_H

/* Copy this file to mqtt_user_config.h and fill the device credentials.
 * mqtt_user_config.h is intentionally ignored by git. */

#define MQTT_DEVICE_ID              "band01"
#define MQTT_USERNAME               "band01"
#define MQTT_PASSWORD               "REPLACE_WITH_DEVICE_PASSWORD"
#define MQTT_CLIENT_ID              "band01-stm32f103"

/* The board's ESP8266 AT firmware does not provide MQTT over TLS.
 * These match the server's documented debug WebSocket endpoint. */
#define MQTT_WS_HOST                "8.146.229.13"
#define MQTT_WS_PORT                80
#define MQTT_WS_HTTP_HOST           "8-146-229-13.sslip.io"
#define MQTT_WS_PATH                "/mqtt"

#endif /* __MQTT_USER_CONFIG_H */

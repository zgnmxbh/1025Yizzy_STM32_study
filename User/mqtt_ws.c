#include "mqtt_ws.h"

#include "FreeRTOS.h"
#include "task.h"
#include "esp8266.h"
#include "mqtt_user_config.h"
#include "ui_bundle.h"

#include <stdio.h>
#include <string.h>

#define WS_MAX_PAYLOAD      4096U
#define WS_TX_MAX           512U
#define WS_CTRL_MAX         128U

static uint8_t s_ws_payload[WS_MAX_PAYLOAD];
static uint8_t s_ws_tx[WS_TX_MAX];
static uint8_t s_mqtt_tx[WS_TX_MAX];
static uint8_t s_ws_ctrl[WS_CTRL_MAX];
static char s_http_header[512];

static uint8_t s_transparent = 0U;
static uint8_t s_ready = 0U;
static uint8_t s_connack_ok = 0U;
static uint8_t s_suback_ok = 0U;
static uint8_t s_frag_active = 0U;
static uint8_t s_frag_opcode = 0U;
static uint16_t s_frag_len = 0U;
static uint16_t s_packet_id = 1U;
static uint32_t s_last_tx_tick = 0U;

static uint8_t ws_read_byte(uint8_t *value, uint32_t timeout_ms)
{
    TickType_t start = xTaskGetTickCount();
    TickType_t wait = pdMS_TO_TICKS(timeout_ms);

    for (;;)
    {
        if (ESP8266_ReadRaw(value, 1U) != 0U)
        {
            return 1U;
        }
        if ((xTaskGetTickCount() - start) >= wait)
        {
            return 0U;
        }
        vTaskDelay(1);
    }
}

static uint8_t ws_send_frame(uint8_t opcode, const uint8_t *payload, uint16_t len)
{
    uint16_t pos = 0U;
    uint32_t mask;
    uint16_t i;

    if ((uint32_t)len + 14U > WS_TX_MAX)
    {
        return 0U;
    }

    s_ws_tx[0] = (uint8_t)(0x80U | (opcode & 0x0FU));
    if (len < 126U)
    {
        s_ws_tx[1] = (uint8_t)(0x80U | len);
        pos = 2U;
    }
    else
    {
        s_ws_tx[1] = 0x80U | 126U;
        s_ws_tx[2] = (uint8_t)((len >> 8) & 0xFFU);
        s_ws_tx[3] = (uint8_t)(len & 0xFFU);
        pos = 4U;
    }

    mask = xTaskGetTickCount() * 2654435761UL;
    s_ws_tx[pos++] = (uint8_t)(mask & 0xFFU);
    s_ws_tx[pos++] = (uint8_t)((mask >> 8) & 0xFFU);
    s_ws_tx[pos++] = (uint8_t)((mask >> 16) & 0xFFU);
    s_ws_tx[pos++] = (uint8_t)((mask >> 24) & 0xFFU);

    for (i = 0U; i < len; i++)
    {
        s_ws_tx[pos + i] = (uint8_t)(payload[i] ^ s_ws_tx[pos - 4U + (i & 3U)]);
    }

    ESP8266_SendRaw(s_ws_tx, (uint16_t)(pos + len));
    s_last_tx_tick = (uint32_t)xTaskGetTickCount();
    return 1U;
}

static uint8_t ws_handshake(void)
{
    char request[384];
    uint16_t n = 0U;
    uint32_t start = (uint32_t)xTaskGetTickCount();

    if (ESP8266_StartTransparentTCP(MQTT_WS_HOST, MQTT_WS_PORT) == 0U)
    {
        return 0U;
    }
    s_transparent = 1U;

    sprintf(request,
            "GET %s HTTP/1.1\r\n"
            "Host: %s\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
            "Sec-WebSocket-Protocol: mqtt\r\n"
            "Sec-WebSocket-Version: 13\r\n\r\n",
            MQTT_WS_PATH, MQTT_WS_HTTP_HOST);
    ESP8266_SendRaw((const uint8_t *)request, (uint16_t)strlen(request));

    while (n < (uint16_t)(sizeof(s_http_header) - 1U))
    {
        uint8_t c;

        if (ws_read_byte(&c, 1000U) == 0U)
        {
            if (((uint32_t)xTaskGetTickCount() - start) > (uint32_t)pdMS_TO_TICKS(10000U))
            {
                return 0U;
            }
            continue;
        }

        s_http_header[n++] = (char)c;
        s_http_header[n] = '\0';
        if ((n >= 4U) &&
            (s_http_header[n - 4U] == '\r') &&
            (s_http_header[n - 3U] == '\n') &&
            (s_http_header[n - 2U] == '\r') &&
            (s_http_header[n - 1U] == '\n'))
        {
            break;
        }
    }

    if (strstr(s_http_header, " 101 ") == 0)
    {
        return 0U;
    }
    if (strstr(s_http_header, "Sec-WebSocket-Protocol: mqtt") == 0)
    {
        return 0U;
    }

    return 1U;
}

static uint16_t mqtt_varint(uint32_t value, uint8_t *out)
{
    uint16_t n = 0U;
    uint8_t byte;

    do
    {
        byte = (uint8_t)(value % 128U);
        value /= 128U;
        if (value > 0U)
        {
            byte |= 0x80U;
        }
        out[n++] = byte;
    } while ((value > 0U) && (n < 4U));

    return n;
}

static uint16_t mqtt_append_string(uint8_t *buf, uint16_t pos, const char *text)
{
    uint16_t len = (uint16_t)strlen(text);

    buf[pos++] = (uint8_t)((len >> 8) & 0xFFU);
    buf[pos++] = (uint8_t)(len & 0xFFU);
    memcpy(buf + pos, text, len);
    return (uint16_t)(pos + len);
}

static uint16_t mqtt_start_packet(uint8_t *out, uint8_t header, const uint8_t *body, uint16_t body_len)
{
    uint8_t var[4];
    uint16_t vl = mqtt_varint(body_len, var);
    uint16_t n = 0U;

    out[n++] = header;
    memcpy(out + n, var, vl);
    n = (uint16_t)(n + vl);
    memcpy(out + n, body, body_len);
    return (uint16_t)(n + body_len);
}

static uint8_t mqtt_send_connect(void)
{
    uint16_t b;
    {
        uint8_t body[256];
        uint16_t p = 0U;

        body[p++] = 0x00U; body[p++] = 0x04U; body[p++] = 'M'; body[p++] = 'Q';
        body[p++] = 'T'; body[p++] = 'T'; body[p++] = 0x04U; body[p++] = 0xC2U;
        body[p++] = 0x00U; body[p++] = 60U;
        p = mqtt_append_string(body, p, MQTT_CLIENT_ID);
        p = mqtt_append_string(body, p, MQTT_USERNAME);
        p = mqtt_append_string(body, p, MQTT_PASSWORD);
        b = mqtt_start_packet(s_mqtt_tx, 0x10U, body, p);
    }

    return ws_send_frame(0x02U, s_mqtt_tx, b);
}

static uint8_t mqtt_send_subscribe(void)
{
    char topic[96];
    uint8_t body[128];
    uint16_t p = 0U;

    sprintf(topic, "bracelet/%s/ui/notify", MQTT_DEVICE_ID);
    body[p++] = (uint8_t)((s_packet_id >> 8) & 0xFFU);
    body[p++] = (uint8_t)(s_packet_id & 0xFFU);
    p = mqtt_append_string(body, p, topic);
    body[p++] = 1U;
    s_packet_id++;
    if (s_packet_id == 0U) s_packet_id = 1U;

    p = mqtt_start_packet(s_mqtt_tx, 0x82U, body, p);
    return ws_send_frame(0x02U, s_mqtt_tx, p);
}

static uint8_t mqtt_varint_decode(const uint8_t *data, uint16_t len, uint16_t *used, uint32_t *value)
{
    uint32_t multiplier = 1U;
    uint32_t result = 0U;
    uint16_t i = 0U;
    uint8_t byte;

    do
    {
        if (i >= len || i >= 4U)
        {
            return 0U;
        }
        byte = data[i++];
        result += (uint32_t)(byte & 0x7FU) * multiplier;
        multiplier *= 128U;
    } while ((byte & 0x80U) != 0U);

    *used = i;
    *value = result;
    return 1U;
}

static void mqtt_send_puback(uint16_t packet_id)
{
    uint8_t pkt[4];

    pkt[0] = 0x40U;
    pkt[1] = 0x02U;
    pkt[2] = (uint8_t)(packet_id >> 8);
    pkt[3] = (uint8_t)packet_id;
    (void)ws_send_frame(0x02U, pkt, 4U);
}

static void mqtt_process_packet(const uint8_t *pkt, uint16_t len)
{
    uint8_t type;
    uint16_t used;
    uint32_t remain;
    uint16_t end;

    if (len < 2U)
    {
        return;
    }

    type = (uint8_t)(pkt[0] >> 4);
    if (mqtt_varint_decode(pkt + 1U, (uint16_t)(len - 1U), &used, &remain) == 0U)
    {
        return;
    }
    if ((uint32_t)used + 1U + remain > len)
    {
        return;
    }
    end = (uint16_t)(1U + used + remain);

    if (type == 2U)                 /* CONNACK */
    {
        if ((end >= 4U) && (pkt[3] == 0U))
        {
            s_connack_ok = 1U;
        }
    }
    else if (type == 9U)            /* SUBACK */
    {
        if (end >= 5U)
        {
            s_suback_ok = 1U;
        }
    }
    else if (type == 3U)            /* PUBLISH from broker */
    {
        uint16_t pos = (uint16_t)(1U + used);
        uint16_t topic_len;
        uint16_t packet_id = 0U;
        unsigned char *topic;
        unsigned char *payload;
        uint16_t payload_len;

        if ((uint16_t)(pos + 2U) > end)
        {
            return;
        }
        topic_len = (uint16_t)(((uint16_t)pkt[pos] << 8) | pkt[pos + 1U]);
        pos = (uint16_t)(pos + 2U);
        if ((uint32_t)pos + topic_len > end)
        {
            return;
        }
        topic = (unsigned char *)pkt + pos;
        pos = (uint16_t)(pos + topic_len);

        if ((pkt[0] & 0x06U) != 0U)
        {
            if ((uint16_t)(pos + 2U) > end)
            {
                return;
            }
            packet_id = (uint16_t)(((uint16_t)pkt[pos] << 8) | pkt[pos + 1U]);
            pos = (uint16_t)(pos + 2U);
        }

        payload = (unsigned char *)pkt + pos;
        payload_len = (uint16_t)(end - pos);

        if ((topic_len == (uint16_t)strlen("bracelet/" MQTT_DEVICE_ID "/ui/notify")) &&
            (memcmp(topic, "bracelet/" MQTT_DEVICE_ID "/ui/notify", topic_len) == 0))
        {
            (void)UIBundle_HandleNotify((const char *)payload, payload_len);
        }

        if ((pkt[0] & 0x06U) == 0x02U)
        {
            mqtt_send_puback(packet_id);
        }
    }
}

static void mqtt_process_payload(const uint8_t *data, uint16_t len)
{
    uint16_t off = 0U;

    while (off + 1U < len)
    {
        uint16_t used;
        uint32_t remain;

        if (mqtt_varint_decode(data + off + 1U, (uint16_t)(len - off - 1U), &used, &remain) == 0U)
        {
            return;
        }
        if ((uint32_t)off + 1U + used + remain > len)
        {
            return;
        }
        mqtt_process_packet(data + off, (uint16_t)(1U + used + remain));
        off = (uint16_t)(off + 1U + used + remain);
    }
}

/* Returns 1=data frame, 2=control handled, 0=timeout, -1=protocol/connection error */
static int8_t ws_read_frame(uint8_t *dest, uint16_t cap, uint8_t *out_opcode,
                            uint8_t *out_fin, uint16_t *out_len, uint32_t timeout_ms)
{
    uint8_t b0, b1;
    uint8_t masked;
    uint8_t fin;
    uint8_t opcode;
    uint32_t payload_len;
    uint8_t ext[8];
    uint8_t mask[4];
    uint8_t *target;
    uint32_t i;

    if (ws_read_byte(&b0, timeout_ms) == 0U)
    {
        return 0;
    }
    if (ws_read_byte(&b1, 1000U) == 0U)
    {
        return -1;
    }

    fin = (uint8_t)((b0 & 0x80U) ? 1U : 0U);
    opcode = (uint8_t)(b0 & 0x0FU);
    masked = (uint8_t)((b1 & 0x80U) ? 1U : 0U);
    payload_len = (uint32_t)(b1 & 0x7FU);

    if (payload_len == 126U)
    {
        if ((ws_read_byte(&ext[0], 1000U) == 0U) ||
            (ws_read_byte(&ext[1], 1000U) == 0U)) return -1;
        payload_len = ((uint32_t)ext[0] << 8) | ext[1];
    }
    else if (payload_len == 127U)
    {
        for (i = 0U; i < 8U; i++)
        {
            if (ws_read_byte(&ext[i], 1000U) == 0U) return -1;
        }
        if ((ext[0] != 0U) || (ext[1] != 0U) || (ext[2] != 0U) || (ext[3] != 0U))
        {
            return -1;
        }
        payload_len = ((uint32_t)ext[4] << 24) | ((uint32_t)ext[5] << 16) |
                      ((uint32_t)ext[6] << 8) | ext[7];
    }

    if (masked)
    {
        for (i = 0U; i < 4U; i++)
        {
            if (ws_read_byte(&mask[i], 1000U) == 0U) return -1;
        }
    }

    if ((opcode & 0x08U) != 0U)
    {
        if (payload_len > WS_CTRL_MAX)
        {
            return -1;
        }
        target = s_ws_ctrl;
        cap = WS_CTRL_MAX;
    }
    else
    {
        target = dest;
    }

    if (payload_len > cap)
    {
        return -1;
    }

    for (i = 0U; i < payload_len; i++)
    {
        if (ws_read_byte(&target[i], 2000U) == 0U) return -1;
    }
    if (masked)
    {
        for (i = 0U; i < payload_len; i++)
        {
            target[i] ^= mask[i & 3U];
        }
    }

    *out_opcode = opcode;
    *out_fin = fin;
    *out_len = (uint16_t)payload_len;

    if (opcode == 0x08U)
    {
        return -1;
    }
    if (opcode == 0x09U)
    {
        (void)ws_send_frame(0x0AU, target, (uint16_t)payload_len);
        return 2;
    }
    if (opcode == 0x0AU)
    {
        return 2;
    }

    return 1;
}

uint8_t MQTT_WS_Begin(void)
{
    TickType_t start;

    s_connack_ok = 0U;
    s_suback_ok = 0U;
    s_ready = 0U;
    s_frag_active = 0U;
    s_frag_len = 0U;

    if (ws_handshake() == 0U)
    {
        return 0U;
    }

    if (mqtt_send_connect() == 0U)
    {
        return 0U;
    }

    start = xTaskGetTickCount();
    while (s_connack_ok == 0U)
    {
        if (MQTT_WS_Poll(50U) == 0U)
        {
            return 0U;
        }
        if ((xTaskGetTickCount() - start) > (TickType_t)pdMS_TO_TICKS(10000U))
        {
            return 0U;
        }
    }

    if (mqtt_send_subscribe() == 0U)
    {
        return 0U;
    }

    start = xTaskGetTickCount();
    while (s_suback_ok == 0U)
    {
        if (MQTT_WS_Poll(50U) == 0U)
        {
            return 0U;
        }
        if ((xTaskGetTickCount() - start) > (TickType_t)pdMS_TO_TICKS(8000U))
        {
            return 0U;
        }
    }

    s_ready = 1U;
    return 1U;
}

uint8_t MQTT_WS_Poll(uint32_t wait_ms)
{
    uint8_t opcode;
    uint8_t fin;
    uint16_t len;
    uint8_t *dest;
    uint16_t cap;
    int8_t result;

    if (s_transparent == 0U)
    {
        return 0U;
    }

    if (s_frag_active != 0U)
    {
        dest = s_ws_payload + s_frag_len;
        cap = (uint16_t)(WS_MAX_PAYLOAD - s_frag_len);
    }
    else
    {
        dest = s_ws_payload;
        cap = WS_MAX_PAYLOAD;
    }

    result = ws_read_frame(dest, cap, &opcode, &fin, &len, wait_ms);
    if (result == 0)
    {
        return 1U;      /* no frame yet; keepalive handled by caller */
    }
    if (result < 0)
    {
        s_ready = 0U;
        return 0U;
    }
    if (result == 2)
    {
        return 1U;
    }

    if ((opcode == 0x00U) && (s_frag_active != 0U))
    {
        s_frag_len = (uint16_t)(s_frag_len + len);
        if ((s_frag_opcode == 0x02U) && (fin != 0U))
        {
            mqtt_process_payload(s_ws_payload, s_frag_len);
            s_frag_active = 0U;
            s_frag_len = 0U;
        }
        return 1U;
    }

    if ((opcode == 0x01U) || (opcode == 0x02U))
    {
        if (s_frag_active != 0U)
        {
            s_ready = 0U;
            return 0U;
        }
        if (fin == 0U)
        {
            s_frag_active = 1U;
            s_frag_opcode = opcode;
            s_frag_len = len;
            return 1U;
        }
        if (opcode == 0x02U)
        {
            mqtt_process_payload(dest, len);
        }
        return 1U;
    }

    return 1U;
}

uint8_t MQTT_WS_PublishTelemetry(const char *json)
{
    char topic[96];
    uint16_t payload_len = (uint16_t)strlen(json);
    uint16_t topic_len;
    uint8_t body[400];
    uint16_t p = 0U;

    if ((s_ready == 0U) || (payload_len > 300U))
    {
        return 0U;
    }

    sprintf(topic, "bracelet/%s/telemetry", MQTT_DEVICE_ID);
    topic_len = (uint16_t)strlen(topic);

    body[p++] = (uint8_t)(topic_len >> 8);
    body[p++] = (uint8_t)(topic_len & 0xFFU);
    memcpy(body + p, topic, topic_len);
    p = (uint16_t)(p + topic_len);
    body[p++] = (uint8_t)(s_packet_id >> 8);
    body[p++] = (uint8_t)(s_packet_id & 0xFFU);
    memcpy(body + p, json, payload_len);
    p = (uint16_t)(p + payload_len);
    s_packet_id++;
    if (s_packet_id == 0U) s_packet_id = 1U;

    p = mqtt_start_packet(s_mqtt_tx, 0x32U, body, p);
    return ws_send_frame(0x02U, s_mqtt_tx, p);
}

void MQTT_WS_KeepAlive(void)
{
    uint8_t ping[2] = { 0xC0U, 0x00U };

    if (s_ready == 0U)
    {
        return;
    }

    if (((uint32_t)xTaskGetTickCount() - s_last_tx_tick) >
        (uint32_t)pdMS_TO_TICKS(25000U))
    {
        (void)ws_send_frame(0x02U, ping, 2U);
    }
}

void MQTT_WS_Stop(void)
{
    if (s_transparent != 0U)
    {
        uint8_t close_frame[2] = { 0x03U, 0xE8U };
        (void)ws_send_frame(0x08U, close_frame, 2U);
        ESP8266_ExitTransparent();
    }
    s_transparent = 0U;
    s_ready = 0U;
    s_frag_active = 0U;
    s_frag_len = 0U;
}

uint8_t MQTT_WS_IsReady(void)
{
    return s_ready;
}

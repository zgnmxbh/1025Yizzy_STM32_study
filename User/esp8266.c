#include "esp8266.h"

#include "FreeRTOS.h"
#include "task.h"

#include "delay.h"
#include "misc.h"
#include <string.h>

#define ESP8266_RX_BUFFER_SIZE      256U
#define ESP8266_RX_BUFFER_MASK      (ESP8266_RX_BUFFER_SIZE - 1U)
#define ESP8266_RESPONSE_MAX        4096U

static volatile uint8_t s_rx_buffer[ESP8266_RX_BUFFER_SIZE];
static volatile uint16_t s_rx_head = 0U;
static volatile uint16_t s_rx_tail = 0U;

static char s_response[ESP8266_RESPONSE_MAX];
static uint8_t s_joined = 0U;
static WiFiScanResult s_scan_results[ESP8266_SCAN_MAX];
static uint8_t s_scan_count = 0U;

static void ESP8266_UART_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    /* PB10 -> USART3_TX */
    gpio.GPIO_Pin = GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    /* PB11 <- USART3_RX */
    gpio.GPIO_Pin = GPIO_Pin_11;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &gpio);

    /* PB8 = CH_PD，PB9 = RST */
    gpio.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_9;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    usart.USART_BaudRate = 115200U;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART3, &usart);

    s_rx_head = 0U;
    s_rx_tail = 0U;

    USART_ClearITPendingBit(USART3, USART_IT_RXNE);
    USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);

    nvic.NVIC_IRQChannel = USART3_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 6U;
    nvic.NVIC_IRQChannelSubPriority = 0U;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_Cmd(USART3, ENABLE);
}

static void ESP8266_ResetHardware(void)
{
    /* 先关掉模块，拉低 RST，再重新上电并释放复位 */
    GPIO_ResetBits(GPIOB, GPIO_Pin_8);    /* CH_PD low */
    GPIO_ResetBits(GPIOB, GPIO_Pin_9);    /* RST low */
    Delay_a(80U);

    GPIO_SetBits(GPIOB, GPIO_Pin_8);      /* CH_PD high */
    Delay_a(30U);
    GPIO_SetBits(GPIOB, GPIO_Pin_9);      /* RST high */
    Delay_a(900U);                        /* 等 ESP8266 启动并进入 AT 状态 */
}

static void ESP8266_SendString(const char *str)
{
    while (*str != '\0')
    {
        while (USART_GetFlagStatus(USART3, USART_FLAG_TXE) == RESET)
        {
        }
        USART_SendData(USART3, (uint16_t)(*str));
        str++;
    }
}

static void ESP8266_RxClear(void)
{
    taskENTER_CRITICAL();
    s_rx_tail = s_rx_head;
    taskEXIT_CRITICAL();
}

static uint8_t ESP8266_GetByte(uint8_t *data)
{
    if (s_rx_tail == s_rx_head)
    {
        return 0U;
    }

    *data = s_rx_buffer[s_rx_tail];
    s_rx_tail = (uint16_t)((s_rx_tail + 1U) & ESP8266_RX_BUFFER_MASK);
    return 1U;
}

/*
 * 发送一条 AT 指令并等待响应。
 * 返回 1：响应中出现 ok_token；
 * 返回 0：出现 fail_token/fail2、超时或发送失败。
 */
static uint8_t ESP8266_Command(const char *command,
                               const char *ok_token,
                               const char *fail_token,
                               const char *fail2_token,
                               uint32_t timeout_ms)
{
    uint16_t len = 0U;
    uint8_t ch;
    uint32_t start;

    ESP8266_RxClear();
    s_response[0] = '\0';

    ESP8266_SendString(command);
    ESP8266_SendString("\r\n");

    start = (uint32_t)xTaskGetTickCount();

    for (;;)
    {
        while (ESP8266_GetByte(&ch) != 0U)
        {
            if (len < (ESP8266_RESPONSE_MAX - 1U))
            {
                s_response[len++] = (char)ch;
                s_response[len] = '\0';
            }
        }

        if ((ok_token != 0) && (strstr(s_response, ok_token) != 0))
        {
            return 1U;
        }

        if ((fail_token != 0) && (strstr(s_response, fail_token) != 0))
        {
            return 0U;
        }

        if ((fail2_token != 0) && (strstr(s_response, fail2_token) != 0))
        {
            return 0U;
        }

        if ((uint32_t)(xTaskGetTickCount() - start) >= timeout_ms)
        {
            return 0U;
        }

        vTaskDelay(1U);
    }
}

void USART3_IRQHandler(void)
{
    uint8_t data;
    uint16_t next;

    if (USART_GetITStatus(USART3, USART_IT_RXNE) != RESET)
    {
        data = (uint8_t)USART_ReceiveData(USART3);
        next = (uint16_t)((s_rx_head + 1U) & ESP8266_RX_BUFFER_MASK);

        if (next != s_rx_tail)
        {
            s_rx_buffer[s_rx_head] = data;
            s_rx_head = next;
        }
    }

    if (USART_GetFlagStatus(USART3, USART_FLAG_ORE) != RESET)
    {
        (void)USART_ReceiveData(USART3);
    }
}

uint8_t ESP8266_Init(void)
{
    uint8_t i;
    uint8_t ok;

    ESP8266_UART_Init();
    ESP8266_ResetHardware();

    ok = 0U;
    for (i = 0U; i < 12U; i++)
    {
        if (ESP8266_Command("AT", "OK", "ERROR", 0, 500U) != 0U)
        {
            ok = 1U;
            break;
        }
        Delay_a(200U);
    }

    if (ok == 0U)
    {
        return 0U;
    }

    (void)ESP8266_Command("ATE0", "OK", "ERROR", 0, 500U);

    if (ESP8266_Command("AT+CWMODE=1", "OK", "ERROR", 0, 1500U) == 0U)
    {
        return 0U;
    }

    (void)ESP8266_Command("AT+CWAUTOCONN=1", "OK", "ERROR", 0, 1000U);

    s_joined = 0U;
    if (ESP8266_Command("AT+CWJAP?", "+CWJAP:", "No AP", "ERROR", 1500U) != 0U)
    {
        s_joined = 1U;
    }

    return 1U;
}

uint8_t ESP8266_Connect(const char *ssid, const char *password)
{
    char command[200];

    if ((ssid == 0) || (ssid[0] == '\0'))
    {
        return 0U;
    }

    if (password == 0)
    {
        password = "";
    }

    /* 先断开会话，保证重新提交凭据时不会沿用旧 AP */
    (void)ESP8266_Command("AT+CWQAP", "OK", "ERROR", 0, 1500U);

    /* AT+CWJAP="ssid","password" */
    strcpy(command, "AT+CWJAP=\"");
    strcat(command, ssid);
    strcat(command, "\",\"");
    strcat(command, password);
    strcat(command, "\"");

    /* 超时设长一些，AT 固件连接路由器可能需要十几秒 */
    if (ESP8266_Command(command, "OK", "FAIL", "ERROR", 25000U) != 0U)
    {
        s_joined = 1U;
        return 1U;
    }

    s_joined = 0U;
    return 0U;
}

uint8_t ESP8266_IsJoined(void)
{
    return s_joined;
}

static void ESP8266_AppendUInt(char *buf, uint16_t value)
{
    char tmp[6];
    uint8_t n = 0U;

    if (value == 0U)
    {
        tmp[n++] = '0';
    }
    else
    {
        while ((value > 0U) && (n < 5U))
        {
            tmp[n++] = (char)('0' + (value % 10U));
            value /= 10U;
        }
    }

    while (n > 0U)
    {
        n--;
        *buf = tmp[n];
        buf++;
    }
    *buf = '\0';
}

uint8_t ESP8266_StartTransparentTCP(const char *host, uint16_t port)
{
    char command[96];
    char port_text[6];

    if ((host == 0) || (host[0] == '\0'))
    {
        return 0U;
    }

    if (ESP8266_Command("AT+CIPMODE=1", "OK", "ERROR", 0, 1500U) == 0U)
    {
        return 0U;
    }

    strcpy(command, "AT+CIPSTART=\"TCP\",\"");
    strcat(command, host);
    strcat(command, "\",");
    ESP8266_AppendUInt(port_text, port);
    strcat(command, port_text);

    if (ESP8266_Command(command, "OK", "ERROR", 0, 8000U) == 0U)
    {
        (void)ESP8266_Command("AT+CIPMODE=0", "OK", "ERROR", 0, 1500U);
        return 0U;
    }

    if (ESP8266_Command("AT+CIPSEND", ">", "ERROR", 0, 2000U) == 0U)
    {
        ESP8266_ExitTransparent();
        return 0U;
    }

    /* 提示符后的字节已经属于 TCP 流，清掉 AT 阶段残留 */
    ESP8266_RxClear();
    return 1U;
}

void ESP8266_SendRaw(const uint8_t *data, uint16_t len)
{
    uint16_t i;

    for (i = 0U; i < len; i++)
    {
        while (USART_GetFlagStatus(USART3, USART_FLAG_TXE) == RESET)
        {
        }
        USART_SendData(USART3, data[i]);
    }
}

uint16_t ESP8266_ReadRaw(uint8_t *data, uint16_t maxlen)
{
    uint16_t n = 0U;

    while ((n < maxlen) && (ESP8266_GetByte(&data[n]) != 0U))
    {
        n++;
    }
    return n;
}

void ESP8266_FlushRaw(void)
{
    ESP8266_RxClear();
}

void ESP8266_ExitTransparent(void)
{
    /* 透传退出要求 +++ 前后各有约 1 秒静默 */
    Delay_a(1100U);
    ESP8266_SendString("+++");
    Delay_a(1200U);

    ESP8266_RxClear();
    (void)ESP8266_Command("AT+CIPMODE=0", "OK", "ERROR", 0, 1500U);
    (void)ESP8266_Command("AT+CIPCLOSE", "OK", "ERROR", 0, 1500U);
}

static uint8_t ESP8266_HexValue(char c)
{
    if ((c >= '0') && (c <= '9')) return (uint8_t)(c - '0');
    if ((c >= 'a') && (c <= 'f')) return (uint8_t)(c - 'a' + 10);
    if ((c >= 'A') && (c <= 'F')) return (uint8_t)(c - 'A' + 10);
    return 0xFFU;
}

static void ESP8266_ScanAdd(const char *ssid, int rssi, uint8_t secure)
{
    uint8_t i;
    int8_t value;
    uint8_t weakest = 0U;

    if (ssid[0] == '\0')
    {
        return;
    }

    /* AT+CWJAP 字符串不支持任意转义；跳过含引号/反斜杠/控制字符的 SSID。 */
    for (i = 0U; ssid[i] != '\0'; i++)
    {
        unsigned char c = (unsigned char)ssid[i];
        if ((c < 32U) || (c == '"') || (c == '\\'))
        {
            return;
        }
    }

    if (rssi < -128) rssi = -128;
    if (rssi > 0) rssi = 0;
    value = (int8_t)rssi;

    /* 同一 SSID 可能有多个 AP：保留信号最强的一条。 */
    for (i = 0U; i < s_scan_count; i++)
    {
        if (strcmp(s_scan_results[i].ssid, ssid) == 0)
        {
            if (value > s_scan_results[i].rssi)
            {
                s_scan_results[i].rssi = value;
            }
            if (secure != 0U)
            {
                s_scan_results[i].secure = 1U;
            }
            return;
        }
    }

    if (s_scan_count < ESP8266_SCAN_MAX)
    {
        strncpy(s_scan_results[s_scan_count].ssid, ssid, 32U);
        s_scan_results[s_scan_count].ssid[32] = '\0';
        s_scan_results[s_scan_count].rssi = value;
        s_scan_results[s_scan_count].secure = (secure != 0U) ? 1U : 0U;
        s_scan_count++;
        return;
    }

    for (i = 1U; i < s_scan_count; i++)
    {
        if (s_scan_results[i].rssi < s_scan_results[weakest].rssi)
        {
            weakest = i;
        }
    }
    if (value > s_scan_results[weakest].rssi)
    {
        strncpy(s_scan_results[weakest].ssid, ssid, 32U);
        s_scan_results[weakest].ssid[32] = '\0';
        s_scan_results[weakest].rssi = value;
        s_scan_results[weakest].secure = (secure != 0U) ? 1U : 0U;
    }
}

static void ESP8266_ParseScanResponse(void)
{
    const char *p = s_response;

    while ((p = strstr(p, "+CWLAP:(")) != 0)
    {
        const char *q = p + 8;      /* after "+CWLAP:(" */
        uint8_t enc = 0U;
        uint8_t secure;
        char ssid[33];
        uint8_t slen = 0U;
        int rssi = 0;
        int sign = 1;

        while ((*q >= '0') && (*q <= '9'))
        {
            enc = (uint8_t)(enc * 10U + (uint8_t)(*q - '0'));
            q++;
        }
        secure = (enc != 0U) ? 1U : 0U;

        while ((*q != '\0') && (*q != ',')) q++;
        if (*q == ',') q++;
        if (*q != '"')
        {
            p = q;
            continue;
        }
        q++;

        while ((*q != '\0') && (*q != '"'))
        {
            char c;

            if ((*q == '\\') && (q[1] != '\0'))
            {
                q++;
                if ((*q == 'x') && (q[1] != '\0') && (q[2] != '\0') &&
                    (ESP8266_HexValue(q[1]) != 0xFFU) &&
                    (ESP8266_HexValue(q[2]) != 0xFFU))
                {
                    c = (char)((ESP8266_HexValue(q[1]) << 4) | ESP8266_HexValue(q[2]));
                    q += 3;
                }
                else if (*q == 'n') { c = '\n'; q++; }
                else if (*q == 'r') { c = '\r'; q++; }
                else if (*q == 't') { c = '\t'; q++; }
                else
                {
                    c = *q;
                    q++;
                }
            }
            else
            {
                c = *q;
                q++;
            }

            if (slen < 32U)
            {
                ssid[slen++] = c;
            }
        }
        ssid[slen] = '\0';

        if (*q == '"') q++;
        if (*q == ',') q++;

        if ((*q == '-') || (*q == '+'))
        {
            sign = (*q == '-') ? -1 : 1;
            q++;
        }
        while ((*q >= '0') && (*q <= '9'))
        {
            rssi = rssi * 10 + (*q - '0');
            q++;
        }
        rssi *= sign;

        if (slen > 0U)
        {
            ESP8266_ScanAdd(ssid, rssi, secure);
        }
        p = q;
    }
}

uint8_t ESP8266_ScanWiFi(void)
{
    uint8_t i;
    uint8_t j;
    WiFiScanResult tmp;

    s_scan_count = 0U;

    /* SSID 可以包含任意可打印字符；用行尾的 "OK\r\n" 避免把 SSID 里的
     * 字母 O/K 误当成命令结束。 */
    if (ESP8266_Command("AT+CWLAP", "OK\r\n", "ERROR\r\n", 0, 20000U) == 0U)
    {
        return 0U;
    }

    ESP8266_ParseScanResponse();

    for (i = 0U; i < s_scan_count; i++)
    {
        for (j = (uint8_t)(i + 1U); j < s_scan_count; j++)
        {
            if (s_scan_results[j].rssi > s_scan_results[i].rssi)
            {
                tmp = s_scan_results[i];
                s_scan_results[i] = s_scan_results[j];
                s_scan_results[j] = tmp;
            }
        }
    }

    return 1U;
}

uint8_t ESP8266_GetScanCount(void)
{
    return s_scan_count;
}

const WiFiScanResult *ESP8266_GetScanResult(uint8_t index)
{
    if (index >= s_scan_count)
    {
        return 0;
    }
    return &s_scan_results[index];
}

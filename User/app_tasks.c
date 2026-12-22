#include "app_tasks.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "key.h"
#include "led.h"
#include "buzzer.h"
#include "uart.h"
#include "dht11.h"
#include "display.h"
#include "touch.h"
#include "mpu6050.h"
#include "pedometer.h"
#include "esp8266.h"
#include "wifi_ui.h"
#include "mqtt_ws.h"
#include "ui_bundle.h"
#include "telemetry.h"
#include <string.h>

/* 两个开关状态由按键任务和串口任务修改，LED/蜂鸣器任务读取；
 * 跨任务共享，必须加 volatile 防止编译器优化缓存 */
static volatile uint8_t s_led_on = 0U;
static volatile uint8_t s_buzzer_on = 0U;

/* 显示任务负责翻转语言和温度单位；DHT 任务提供温湿度 */
static volatile uint8_t s_ui_language = DISPLAY_LANG_CN;
static volatile uint8_t s_ui_unit = DISPLAY_UNIT_C;
static volatile uint8_t s_dht_temp = 0U;
static volatile uint8_t s_dht_humi = 0U;
static volatile uint8_t s_dht_valid = 0U;
static volatile uint32_t s_step_count = 0U;
static volatile uint8_t s_wifi_status = WIFI_STATUS_INIT;
static volatile uint8_t s_wifi_scan_request = 0U;

/* 串口发送互斥量，避免 DHT11 数据与命令回显交错 */
static SemaphoreHandle_t s_uart_mutex = 0;

typedef struct
{
    uint16_t x;
    uint16_t y;
} UI_TouchEvent;

typedef struct
{
    char ssid[33];
    char password[65];
} WiFiRequest;

static QueueHandle_t s_ui_touch_queue = 0;
static QueueHandle_t s_wifi_request_queue = 0;

static void DHT11_SendUART(uint8_t temp, uint8_t humi, uint8_t valid)
{
    if (valid == 0U)
    {
        UART_SendString("DHT11 error\r\n");
        return;
    }

    UART_SendString("Temp: ");
    UART_SendByte((uint8_t)('0' + (temp / 10U)));
    UART_SendByte((uint8_t)('0' + (temp % 10U)));
    UART_SendString(" C, Humi: ");

    UART_SendByte((uint8_t)('0' + (humi / 10U)));
    UART_SendByte((uint8_t)('0' + (humi % 10U)));
    UART_SendString(" %\r\n");
}

/* 按键任务：K1 切换 LED，K2 切换蜂鸣器 */
static void Task_Key(void *arg)
{
    uint8_t event;

    (void)arg;

    for (;;)
    {
        event = Key_Scan();

        if ((event & KEY_EVENT_K1) != 0U)
        {
            s_led_on = (s_led_on == 0U) ? 1U : 0U;
        }

        if ((event & KEY_EVENT_K2) != 0U)
        {
            s_buzzer_on = (s_buzzer_on == 0U) ? 1U : 0U;
        }

        vTaskDelay(pdMS_TO_TICKS(5U));
    }
}

/* 串口命令任务：收到 1/2/3/4 后控制 LED/蜂鸣器，并回显字符 */
static void Task_UART(void *arg)
{
    uint8_t data;

    (void)arg;

    for (;;)
    {
        /* 把环形缓冲区中的数据全部取出处理，避免回显时丢数据 */
        while (UART_ReadByte(&data) != 0U)
        {
            xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
            UART_SendByte(data);
            xSemaphoreGive(s_uart_mutex);

            switch (data)
            {
            case '1':
                s_led_on = 1U;
                break;

            case '2':
                s_led_on = 0U;
                break;

            case '3':
                s_buzzer_on = 1U;
                break;

            case '4':
                s_buzzer_on = 0U;
                break;

            default:
                break;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(1U));
    }
}

/* LED 任务：红 -> 绿 -> 蓝 -> 白，白色保持到被关闭 */
static void Task_LED(void *arg)
{
    (void)arg;

    for (;;)
    {
        if (s_led_on == 0U)
        {
            LED_Off();
            vTaskDelay(pdMS_TO_TICKS(20U));
            continue;
        }

        LED_Red();
        vTaskDelay(pdMS_TO_TICKS(500U));
        if (s_led_on == 0U)
        {
            continue;
        }

        LED_Green();
        vTaskDelay(pdMS_TO_TICKS(500U));
        if (s_led_on == 0U)
        {
            continue;
        }

        LED_Blue();
        vTaskDelay(pdMS_TO_TICKS(500U));
        if (s_led_on == 0U)
        {
            continue;
        }

        LED_White();
        while (s_led_on != 0U)
        {
            vTaskDelay(pdMS_TO_TICKS(20U));
        }

        LED_Off();
    }
}

/* 蜂鸣器任务：开启时持续响，关闭时静音 */
static void Task_Buzzer(void *arg)
{
    (void)arg;

    for (;;)
    {
        if (s_buzzer_on != 0U)
        {
            Buzzer_On();
        }
        else
        {
            Buzzer_Off();
        }

        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

/* DHT11 采集 + 串口回传任务，屏幕由 Task_Display 负责 */
static void Task_DHT(void *arg)
{
    uint8_t temp = 0U;
    uint8_t humi = 0U;
    uint8_t valid;

    (void)arg;

    vTaskDelay(pdMS_TO_TICKS(1000U));   /* 等 DHT11 上电稳定 */

    for (;;)
    {
        valid = (DHT11_Read(&temp, &humi) == 0U) ? 1U : 0U;

        s_dht_temp = temp;
        s_dht_humi = humi;
        s_dht_valid = valid;

        xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
        DHT11_SendUART(temp, humi, valid);
        xSemaphoreGive(s_uart_mutex);

        vTaskDelay(pdMS_TO_TICKS(2000U));
    }
}

static void MPU6050_SendUInt(uint32_t value)
{
    char buf[10];
    uint8_t n = 0U;

    if (value == 0U)
    {
        UART_SendByte('0');
        return;
    }

    while ((value > 0U) && (n < 10U))
    {
        buf[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    }

    while (n > 0U)
    {
        n--;
        UART_SendByte((uint8_t)buf[n]);
    }
}

/* 输出定点小数，value 为放大 10^decimals 后的整数 */
static void MPU6050_SendFixed(int32_t value, uint8_t decimals)
{
    uint32_t v;
    uint32_t scale = 1U;
    uint8_t i;

    if (value < 0)
    {
        UART_SendByte('-');
        v = (uint32_t)(-value);
    }
    else
    {
        v = (uint32_t)value;
    }

    for (i = 0U; i < decimals; i++)
    {
        scale *= 10U;
    }

    MPU6050_SendUInt(v / scale);

    if (decimals > 0U)
    {
        UART_SendByte('.');
        v %= scale;

        for (i = decimals; i > 0U; i--)
        {
            scale /= 10U;
            UART_SendByte((uint8_t)('0' + ((v / scale) % 10U)));
        }
    }
}

static void MPU6050_SendUART(const MPU6050_Data *data, uint32_t steps)
{
    UART_SendString("MPU6050 AX=");
    MPU6050_SendFixed(((int32_t)data->accel_x * 100L) / 16384L, 2U);
    UART_SendString("g AY=");
    MPU6050_SendFixed(((int32_t)data->accel_y * 100L) / 16384L, 2U);
    UART_SendString("g AZ=");
    MPU6050_SendFixed(((int32_t)data->accel_z * 100L) / 16384L, 2U);
    UART_SendString("g GX=");
    MPU6050_SendFixed(((int32_t)data->gyro_x * 100L) / 164L, 1U);
    UART_SendString("dps GY=");
    MPU6050_SendFixed(((int32_t)data->gyro_y * 100L) / 164L, 1U);
    UART_SendString("dps GZ=");
    MPU6050_SendFixed(((int32_t)data->gyro_z * 100L) / 164L, 1U);
    UART_SendString("dps T=");
    MPU6050_SendFixed(((int32_t)data->temp_raw * 100L) / 340L + 3653L, 2U);
    UART_SendString("C Steps=");
    MPU6050_SendUInt(steps);
    UART_SendString("\r\n");
}

/* MPU6050 任务：50 Hz 采样计步，每 500 ms 输出一次数据 */
static void Task_MPU6050(void *arg)
{
    MPU6050_Data data;
    Pedometer pedometer;
    uint8_t ready = 0U;
    uint32_t now_ms;
    uint32_t last_report_ms = 0U;

    (void)arg;

    Pedometer_Init(&pedometer);

    for (;;)
    {
        if (ready == 0U)
        {
            if (MPU6050_Init() != 0U)
            {
                ready = 1U;
            }
            else
            {
                xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
                UART_SendString("MPU6050 not found\r\n");
                xSemaphoreGive(s_uart_mutex);

                vTaskDelay(pdMS_TO_TICKS(2000U));
                continue;
            }
        }

        if (MPU6050_Read(&data) != 0U)
        {
            now_ms = (uint32_t)xTaskGetTickCount();
            Pedometer_Update(&pedometer, &data, now_ms);
            s_step_count = Pedometer_GetSteps(&pedometer);

            if ((uint32_t)(now_ms - last_report_ms) >= 500U)
            {
                xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
                MPU6050_SendUART(&data, s_step_count);
                xSemaphoreGive(s_uart_mutex);

                last_report_ms = now_ms;
            }
        }
        else
        {
            ready = 0U;

            xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
            UART_SendString("MPU6050 read error\r\n");
            xSemaphoreGive(s_uart_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

static void WiFi_Log(const char *text)
{
    xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
    UART_SendString(text);
    xSemaphoreGive(s_uart_mutex);
}

static void WiFi_ScanNow(void)
{
    uint8_t ok = ESP8266_ScanWiFi();
    WiFiUI_ScanComplete(ok);
    WiFi_Log((ok != 0U) ? "WiFi scan done\r\n" : "WiFi scan failed\r\n");
}

/* MQTT/WebSocket 云连接循环。
 * 返回 1 表示收到了屏幕提交的新 WiFi 配置（request 中），0 表示 WiFi 已掉线需要重连。
 * Task_WiFi 独占 USART3 / ESP8266，避免 AT 命令与透传数据交错。 */
static uint8_t WiFi_CloudRun(WiFiRequest *request)
{
    uint8_t mqtt_ready = 0U;
    char telemetry[128];
    uint32_t now_ms;

    for (;;)
    {
        if (xQueueReceive(s_wifi_request_queue, request, 0) == pdPASS)
        {
            MQTT_WS_Stop();
            return 1U;
        }

        if (s_wifi_scan_request != 0U)
        {
            s_wifi_scan_request = 0U;
            MQTT_WS_Stop();
            mqtt_ready = 0U;
            WiFi_ScanNow();
            continue;
        }

        if (s_wifi_status != WIFI_STATUS_CONNECTED)
        {
            return 0U;
        }

        if (mqtt_ready == 0U)
        {
            if (MQTT_WS_Begin() != 0U)
            {
                mqtt_ready = 1U;
                Telemetry_Reset();
                WiFi_Log("MQTT connected\r\n");
            }
            else
            {
                MQTT_WS_Stop();
                WiFi_Log("MQTT connect failed\r\n");
                vTaskDelay(pdMS_TO_TICKS(2000U));
                continue;
            }
        }

        if (MQTT_WS_Poll(50U) == 0U)
        {
            mqtt_ready = 0U;
            MQTT_WS_Stop();
            WiFi_Log("MQTT disconnected, retry\r\n");
            vTaskDelay(pdMS_TO_TICKS(1000U));
            continue;
        }

        now_ms = (uint32_t)xTaskGetTickCount() * (uint32_t)portTICK_PERIOD_MS;
        if (Telemetry_Step(now_ms, s_dht_valid, s_dht_temp, s_dht_humi,
                           s_step_count, telemetry, sizeof(telemetry)) != 0U)
        {
            if (MQTT_WS_PublishTelemetry(telemetry) == 0U)
            {
                mqtt_ready = 0U;
                MQTT_WS_Stop();
                WiFi_Log("MQTT publish failed, retry\r\n");
                vTaskDelay(pdMS_TO_TICKS(1000U));
                continue;
            }
        }

        MQTT_WS_KeepAlive();
    }
}

/* ESP8266 任务：启动 AT 模块，接收屏幕提交的 WiFi 配置并连接，
 * 连接后进入 MQTT over WebSocket 云循环。 */
static void Task_WiFi(void *arg)
{
    WiFiRequest request;
    uint8_t esp_ready = 0U;

    (void)arg;

    if (ESP8266_Init() != 0U)
    {
        esp_ready = 1U;
        s_wifi_status = (ESP8266_IsJoined() != 0U) ?
                        WIFI_STATUS_CONNECTED : WIFI_STATUS_READY;
        WiFi_Log("ESP8266 ready\r\n");
    }
    else
    {
        s_wifi_status = WIFI_STATUS_NO_ESP;
        WiFi_Log("ESP8266 not found\r\n");
    }

    for (;;)
    {
        if (s_wifi_scan_request != 0U)
        {
            s_wifi_scan_request = 0U;
            if (esp_ready == 0U)
            {
                if (ESP8266_Init() != 0U)
                {
                    esp_ready = 1U;
                    s_wifi_status = (ESP8266_IsJoined() != 0U) ?
                                    WIFI_STATUS_CONNECTED : WIFI_STATUS_READY;
                    WiFi_Log("ESP8266 ready\r\n");
                }
                else
                {
                    s_wifi_status = WIFI_STATUS_NO_ESP;
                }
            }
            if (esp_ready != 0U)
            {
                WiFi_ScanNow();
            }
            else
            {
                WiFiUI_ScanComplete(0U);
            }
            continue;
        }

        if ((esp_ready != 0U) && (s_wifi_status == WIFI_STATUS_CONNECTED))
        {
            if (WiFi_CloudRun(&request) != 0U)
            {
                s_wifi_status = WIFI_STATUS_CONNECTING;
                if (ESP8266_Connect(request.ssid, request.password) != 0U)
                {
                    s_wifi_status = WIFI_STATUS_CONNECTED;
                    WiFi_Log("WiFi connected\r\n");
                }
                else
                {
                    esp_ready = 0U;
                    s_wifi_status = WIFI_STATUS_FAILED;
                    WiFi_Log("WiFi connect failed\r\n");
                }
            }
            else
            {
                esp_ready = 0U;
            }
            continue;
        }

        if (xQueueReceive(s_wifi_request_queue, &request,
                          pdMS_TO_TICKS(100U)) == pdPASS)
        {
            if (esp_ready == 0U)
            {
                if (ESP8266_Init() != 0U)
                {
                    esp_ready = 1U;
                }
                else
                {
                    s_wifi_status = WIFI_STATUS_NO_ESP;
                    WiFi_Log("ESP8266 not found\r\n");
                    continue;
                }
            }

            s_wifi_status = WIFI_STATUS_CONNECTING;
            if (ESP8266_Connect(request.ssid, request.password) != 0U)
            {
                s_wifi_status = WIFI_STATUS_CONNECTED;
                WiFi_Log("WiFi connected\r\n");
            }
            else
            {
                esp_ready = 0U;
                s_wifi_status = WIFI_STATUS_FAILED;
                WiFi_Log("WiFi connect failed\r\n");
            }
        }
        else if ((esp_ready != 0U) && (s_wifi_status == WIFI_STATUS_READY) &&
                 (ESP8266_IsJoined() != 0U))
        {
            /* 模块因 CWAUTOCONN 已连上上次的 AP */
            s_wifi_status = WIFI_STATUS_CONNECTED;
            WiFi_Log("WiFi connected\r\n");
        }
    }
}

/* 触摸任务：去抖后把触摸坐标发送给显示任务 */
static void Task_Touch(void *arg)
{
    uint16_t raw_x;
    uint16_t raw_y;
    int32_t x;
    int32_t y;
    uint8_t down;
    uint8_t last_down = 0U;
    uint8_t stable_count = 0U;
    uint8_t sent = 0U;
    UI_TouchEvent event;

    (void)arg;

    for (;;)
    {
        down = Touch_GetPoint(&raw_x, &raw_y, &x, &y);

        if (down != 0U)
        {
            if (last_down == 0U)
            {
                stable_count = 0U;
                sent = 0U;
            }

            if (stable_count < 2U)
            {
                stable_count++;
            }

            if ((stable_count >= 2U) && (sent == 0U))
            {
                event.x = (uint16_t)x;
                event.y = (uint16_t)y;
                if (xQueueSend(s_ui_touch_queue, &event, 0) == pdPASS)
                {
                    sent = 1U;
                }
            }

            last_down = 1U;
        }
        else
        {
            last_down = 0U;
            stable_count = 0U;
            sent = 0U;
        }

        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

/* 显示任务：唯一操作 LCD 的任务，管理普通数据页、下载界面页和 WiFi 配置页 */
static void Task_Display(void *arg)
{
    uint8_t page = 0U;                   /* 0=普通数据，1=下载界面，2=WiFi 配置 */
    uint8_t wifi_return_page = 0U;
    uint8_t pending_ui = 0U;
    uint8_t force_draw = 1U;
    uint8_t language;
    uint8_t unit;
    uint8_t last_language = 0xFFU;
    uint8_t last_unit = 0xFFU;
    uint8_t last_temp = 0U;
    uint8_t last_humi = 0U;
    uint8_t last_valid = 0xFFU;
    uint32_t last_steps = 0xFFFFFFFFU;
    uint8_t last_wifi = 0xFFU;
    uint8_t custom_temp = 0xFFU;
    uint8_t custom_humi = 0xFFU;
    uint8_t custom_valid = 0xFFU;
    uint32_t custom_steps = 0xFFFFFFFFU;
    uint32_t last_custom_draw_ms = 0U;
    uint32_t now_ms;
    UI_TouchEvent touch;
    WiFiUI_Event event;
    WiFiRequest request;

    (void)arg;

    WiFiUI_Init();

    for (;;)
    {
        if (UIBundle_TakeUpdated() != 0U)
        {
            pending_ui = 1U;
        }

        if ((pending_ui != 0U) && (page != 2U))
        {
            if (UIBundle_HasUI() != 0U)
            {
                page = 1U;
                force_draw = 1U;
            }
            pending_ui = 0U;
        }

        while (xQueueReceive(s_ui_touch_queue, &touch, 0) == pdPASS)
        {
            if (page == 0U)
            {
                if ((touch.x >= DISPLAY_WIFI_BTN_X) &&
                    (touch.x < (DISPLAY_WIFI_BTN_X + DISPLAY_WIFI_BTN_W)) &&
                    (touch.y >= DISPLAY_WIFI_BTN_Y) &&
                    (touch.y < (DISPLAY_WIFI_BTN_Y + DISPLAY_WIFI_BTN_H)))
                {
                    wifi_return_page = 0U;
                    page = 2U;
                    WiFiUI_Draw(s_wifi_status);
                    last_wifi = s_wifi_status;
                }
                else if ((UIBundle_HasUI() != 0U) &&
                         (touch.x >= DISPLAY_UI_BTN_X) &&
                         (touch.x < (DISPLAY_UI_BTN_X + DISPLAY_UI_BTN_W)) &&
                         (touch.y >= DISPLAY_UI_BTN_Y) &&
                         (touch.y < (DISPLAY_UI_BTN_Y + DISPLAY_UI_BTN_H)))
                {
                    page = 1U;
                    force_draw = 1U;
                }
                else if ((touch.y >= 260U) && (touch.y <= 305U))
                {
                    if ((touch.x >= 10U) && (touch.x <= 115U))
                    {
                        s_ui_language ^= 1U;      /* 中文 <-> English */
                    }
                    else if ((touch.x >= 125U) && (touch.x <= 230U))
                    {
                        s_ui_unit ^= 1U;          /* 摄氏度 <-> 华氏度 */
                    }
                }
            }
            else if (page == 1U)
            {
                if ((touch.y >= 260U) && (touch.y <= 305U))
                {
                    if ((touch.x >= 10U) && (touch.x <= 115U))
                    {
                        page = 0U;
                        last_language = 0xFFU;
                        last_unit = 0xFFU;
                        force_draw = 1U;
                    }
                    else if ((touch.x >= 125U) && (touch.x <= 230U))
                    {
                        wifi_return_page = 1U;
                        page = 2U;
                        WiFiUI_Draw(s_wifi_status);
                        last_wifi = s_wifi_status;
                    }
                }
            }
            else
            {
                event = WiFiUI_HandleTouch(touch.x, touch.y);

                if (event == WIFI_UI_EVENT_BACK)
                {
                    page = (pending_ui != 0U) ? 1U : wifi_return_page;
                    pending_ui = 0U;
                    last_language = 0xFFU;
                    last_unit = 0xFFU;
                    force_draw = 1U;
                }
                else if (event == WIFI_UI_EVENT_CONNECT)
                {
                    if (s_wifi_status != WIFI_STATUS_CONNECTING)
                    {
                        strcpy(request.ssid, WiFiUI_GetSSID());
                        strcpy(request.password, WiFiUI_GetPassword());
                        (void)xQueueSend(s_wifi_request_queue, &request, 0);
                    }
                }
                else if (event == WIFI_UI_EVENT_SCAN)
                {
                    s_wifi_scan_request = 1U;
                    WiFiUI_Draw(s_wifi_status);
                    last_wifi = s_wifi_status;
                }
                else if (event == WIFI_UI_EVENT_REDRAW)
                {
                    WiFiUI_Draw(s_wifi_status);
                    last_wifi = s_wifi_status;
                }
            }
        }

        language = s_ui_language;
        unit = s_ui_unit;

        if (page == 0U)
        {
            if ((language != last_language) || (unit != last_unit) ||
                (force_draw != 0U))
            {
                Display_DrawFrame(language, unit);
                Display_DrawValues(language, unit, s_dht_temp, s_dht_humi,
                                   s_dht_valid, s_step_count);
                Display_DrawWiFiButton(s_wifi_status);
                if (UIBundle_HasUI() != 0U)
                {
                    Display_DrawUIButton();
                }

                last_language = language;
                last_unit = unit;
                last_temp = s_dht_temp;
                last_humi = s_dht_humi;
                last_valid = s_dht_valid;
                last_steps = s_step_count;
                last_wifi = s_wifi_status;
                force_draw = 0U;
            }
            else
            {
                if ((s_dht_temp != last_temp) || (s_dht_humi != last_humi) ||
                    (s_dht_valid != last_valid) || (s_step_count != last_steps))
                {
                    Display_DrawValues(language, unit, s_dht_temp, s_dht_humi,
                                       s_dht_valid, s_step_count);

                    last_temp = s_dht_temp;
                    last_humi = s_dht_humi;
                    last_valid = s_dht_valid;
                    last_steps = s_step_count;
                }

                if (s_wifi_status != last_wifi)
                {
                    Display_DrawWiFiButton(s_wifi_status);
                    last_wifi = s_wifi_status;
                }
            }
        }
        else if (page == 1U)
        {
            if (UIBundle_HasUI() == 0U)
            {
                page = 0U;
                force_draw = 1U;
                last_language = 0xFFU;
                last_unit = 0xFFU;
                continue;
            }

            now_ms = (uint32_t)xTaskGetTickCount() * (uint32_t)portTICK_PERIOD_MS;
            if ((force_draw != 0U) ||
                ((s_dht_temp != custom_temp) || (s_dht_humi != custom_humi) ||
                 (s_dht_valid != custom_valid) || (s_step_count != custom_steps)))
            {
                if ((force_draw != 0U) ||
                    ((uint32_t)(now_ms - last_custom_draw_ms) >= 300U))
                {
                    UIBundle_Draw(s_dht_temp, s_dht_humi, s_dht_valid, s_step_count);
                    Display_DrawCustomBar(s_wifi_status);

                    custom_temp = s_dht_temp;
                    custom_humi = s_dht_humi;
                    custom_valid = s_dht_valid;
                    custom_steps = s_step_count;
                    last_custom_draw_ms = now_ms;
                    last_wifi = s_wifi_status;
                    force_draw = 0U;
                }
            }
            else if (s_wifi_status != last_wifi)
            {
                Display_DrawCustomBar(s_wifi_status);
                last_wifi = s_wifi_status;
            }
        }
        else
        {
            if (WiFiUI_TakeScanChanged() != 0U)
            {
                WiFiUI_Draw(s_wifi_status);
                last_wifi = s_wifi_status;
            }
            if (s_wifi_status != last_wifi)
            {
                WiFiUI_Draw(s_wifi_status);
                last_wifi = s_wifi_status;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

void AppTasks_Start(void)
{
    UIBundle_Init();

    s_uart_mutex = xSemaphoreCreateMutex();
    if (s_uart_mutex == 0)
    {
        while (1)
        {
        }
    }

    s_ui_touch_queue = xQueueCreate(8U, sizeof(UI_TouchEvent));
    if (s_ui_touch_queue == 0)
    {
        while (1)
        {
        }
    }

    s_wifi_request_queue = xQueueCreate(1U, sizeof(WiFiRequest));
    if (s_wifi_request_queue == 0)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_Key, "KEY", 128U, 0, 3U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_UART, "UART", 128U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_LED, "LED", 128U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_Buzzer, "BEEP", 128U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_DHT, "DHT", 256U, 0, 4U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_WiFi, "WIFI", 768U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_MPU6050, "MPU", 256U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_Touch, "TOUCH", 128U, 0, 3U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_Display, "DISPLAY", 640U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }
}

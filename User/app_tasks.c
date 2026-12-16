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

/* 两个开关状态，由按键任务和串口任务修改，LED/蜂鸣器任务读取 */
static volatile uint8_t s_led_on = 0U;
static volatile uint8_t s_buzzer_on = 0U;

/* 串口发送互斥量，避免 DHT11 数据与命令回显交错 */
static SemaphoreHandle_t s_uart_mutex = 0;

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
        if (UART_ReadByte(&data) != 0U)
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

/* DHT11 + 屏幕 + 串口回传任务 */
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

        Display_ShowDHT11(temp, humi, valid);

        xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
        DHT11_SendUART(temp, humi, valid);
        xSemaphoreGive(s_uart_mutex);

        vTaskDelay(pdMS_TO_TICKS(2000U));
    }
}

void AppTasks_Start(void)
{
    s_uart_mutex = xSemaphoreCreateMutex();
    if (s_uart_mutex == 0)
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
}

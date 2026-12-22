#include "stm32f10x.h"
#include "misc.h"
#include "FreeRTOS.h"
#include "task.h"

#include "delay.h"
#include "buzzer.h"
#include "led.h"
#include "key.h"
#include "uart.h"
#include "dht11.h"
#include "display.h"
#include "touch.h"
#include "touch_cal.h"
#include "app_tasks.h"

/* 调试诊断输出：默认关闭，需要看 LCD ID 时改成 1 */
#ifndef APP_DEBUG_LCD_ID
#define APP_DEBUG_LCD_ID    0
#endif

#if APP_DEBUG_LCD_ID
#include "bsp_ili9341_lcd.h"

/* 把 16 位数据以十六进制通过串口输出 */
static void UART_SendHex16Value(uint16_t value)
{
    static const char hex[] = "0123456789ABCDEF";

    UART_SendByte((uint8_t)hex[(value >> 12) & 0x0FU]);
    UART_SendByte((uint8_t)hex[(value >> 8) & 0x0FU]);
    UART_SendByte((uint8_t)hex[(value >> 4) & 0x0FU]);
    UART_SendByte((uint8_t)hex[value & 0x0FU]);
    UART_SendString("\r\n");
}

static void UART_SendHex16(uint16_t value)
{
    UART_SendString("LCD ID: 0x");
    UART_SendHex16Value(value);
}
#endif

int main(void)
{
    Delay_Init();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    Buzzer_Init();                   /* PA8，默认关闭 */
    LED_Init();                      /* PB5/PB0/PB1，默认熄灭 */
    Key_Init();                      /* K1=PA0，K2=PC13 */

    UART_Init();                     /* USART1，115200，8N1 */
    UART_SendString("reset\r\n");

    DHT11_Init();                    /* DHT11 数据线 PE6 */
    Display_Init();                  /* 3.2 寸 ILI9341 屏幕 */
#if APP_DEBUG_LCD_ID
    UART_SendHex16(ILI9341_ReadID());
#endif
    Touch_Init();                    /* 3.2 寸电阻触摸屏 XPT2046 */
    TouchCalibration_Run();          /* 上电后 4x3 点阵，依次触摸 12 点重新校准 */

    AppTasks_Start();                /* 创建全部 FreeRTOS 子任务 */
    vTaskStartScheduler();           /* 启动 FreeRTOS 调度器 */

    while (1)
    {
    }
}

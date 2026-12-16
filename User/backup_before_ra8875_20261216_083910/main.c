#include "stm32f10x.h"
#include "delay.h"
#include "buzzer.h"
#include "buzzer_fsm.h"
#include "led.h"
#include "led_fsm.h"
#include "key.h"
#include "uart.h"
#include "dht11.h"
#include "display.h"
#include "bsp_ili9341_lcd.h"

/* 把 16 位数据以十六进制通过串口输出 */
static void UART_SendHex16(uint16_t value)
{
    static const char hex[] = "0123456789ABCDEF";

    UART_SendString("LCD ID: 0x");
    UART_SendByte((uint8_t)hex[(value >> 12) & 0x0FU]);
    UART_SendByte((uint8_t)hex[(value >> 8) & 0x0FU]);
    UART_SendByte((uint8_t)hex[(value >> 4) & 0x0FU]);
    UART_SendByte((uint8_t)hex[value & 0x0FU]);
    UART_SendString("\r\n");
}

/* 把 DHT11 数据通过 USART1 发回电脑 */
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

int main(void)
{
    uint8_t key_event;
    uint8_t uart_data;
    uint8_t led_on = 0U;
    uint8_t buzzer_on = 0U;
    uint8_t temp = 0U;
    uint8_t humi = 0U;
    uint32_t last_dht_tick;

    Delay_Init();                    /* 1 ms 时基 */

    Buzzer_Init();                   /* 蜂鸣器 PA8 硬件初始化 */
    BuzzerFSM_Init();                /* 蜂鸣器状态机初始化，默认关闭 */

    LED_Init();                      /* RGB 灯 PB5/PB0/PB1 初始化 */
    LEDFSM_Init();                   /* RGB 状态机初始化，默认熄灭 */

    Key_Init();                      /* K1=PA0，K2=PC13 */

    UART_Init();                     /* USART1，115200，8N1 */
    UART_SendString("reset\r\n");    /* 上电或按复位后发送 reset */

    DHT11_Init();                    /* DHT11 数据线 PE6，开漏输出 */
    Display_Init();                  /* ILI9341 屏幕初始化，显示固定标签 */
    UART_SendHex16(ILI9341_ReadID());/* 串口打印 LCD ID，便于判断屏幕型号 */
    Display_ShowDHT11(0U, 0U, 0U);   /* 第一次读取前先显示 "--" */

    last_dht_tick = Delay_GetTick(); /* 之后每 2 秒读取一次 */

    /*
     * 串口单字符命令：
     *   '1'：LED 红 -> 绿 -> 蓝 -> 白（每步 500 ms）
     *   '2'：LED 熄灭
     *   '3'：蜂鸣器启动
     *   '4'：蜂鸣器停止
     * 其他字符忽略；收到的字符会原样回显。
     */
    while (1)
    {
        key_event = Key_Scan();

        if ((key_event & KEY_EVENT_K1) != 0U)
        {
            if (led_on != 0U)
            {
                LEDFSM_Stop();
                led_on = 0U;
            }
            else
            {
                LEDFSM_Start();
                led_on = 1U;
            }
        }

        if ((key_event & KEY_EVENT_K2) != 0U)
        {
            if (buzzer_on != 0U)
            {
                BuzzerFSM_Stop();
                buzzer_on = 0U;
            }
            else
            {
                BuzzerFSM_Start();
                buzzer_on = 1U;
            }
        }

        if (UART_ReadByte(&uart_data) != 0U)
        {
            UART_SendByte(uart_data);        /* 回显收到的字符 */

            switch (uart_data)
            {
            case '1':
                LEDFSM_Start();
                led_on = 1U;
                break;

            case '2':
                LEDFSM_Stop();
                led_on = 0U;
                break;

            case '3':
                BuzzerFSM_Start();
                buzzer_on = 1U;
                break;

            case '4':
                BuzzerFSM_Stop();
                buzzer_on = 0U;
                break;

            default:
                break;
            }
        }

        BuzzerFSM_Task();            /* 蜂鸣器非阻塞任务 */
        LEDFSM_Task();               /* RGB 灯非阻塞任务 */

        if ((uint32_t)(Delay_GetTick() - last_dht_tick) >= 2000U)
        {
            last_dht_tick = Delay_GetTick();

            if (DHT11_Read(&temp, &humi) == 0U)
            {
                Display_ShowDHT11(temp, humi, 1U);
                DHT11_SendUART(temp, humi, 1U);
            }
            else
            {
                Display_ShowDHT11(temp, humi, 0U);
                DHT11_SendUART(temp, humi, 0U);
            }
        }
    }
}

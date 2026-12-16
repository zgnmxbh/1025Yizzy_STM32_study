#include "stm32f10x.h"
#include "delay.h"
#include "buzzer.h"
#include "buzzer_fsm.h"
#include "led.h"
#include "led_fsm.h"
#include "key.h"
#include "uart.h"

int main(void)
{
    uint8_t key_event;
    uint8_t uart_data;
    uint8_t led_on = 0U;
    uint8_t buzzer_on = 0U;

    Delay_Init();                    /* 1 ms 时基 */

    Buzzer_Init();                   /* 蜂鸣器 PA8 硬件初始化 */
    BuzzerFSM_Init();                /* 蜂鸣器状态机初始化，默认关闭 */

    LED_Init();                      /* RGB 灯 PB5/PB0/PB1 初始化 */
    LEDFSM_Init();                   /* RGB 状态机初始化，默认熄灭 */

    Key_Init();                      /* K1=PA0，K2=PC13 */

    UART_Init();                     /* USART1，115200，8N1 */
    UART_SendString("reset\r\n");    /* 上电或按复位后发送 reset */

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
    }
}

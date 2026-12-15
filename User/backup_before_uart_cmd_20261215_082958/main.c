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
     * 上电不启动蜂鸣器和灯，等按键：
     *   K1 按一下：RGB 灯“红 -> 绿 -> 蓝 -> 白”，再按一下关闭；
     *   K2 按一下：蜂鸣器发“我想下课”电码，再按一下关闭。
     * 串口收到的数据会原样回发给电脑。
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

        BuzzerFSM_Task();            /* 蜂鸣器非阻塞任务 */
        LEDFSM_Task();               /* RGB 灯非阻塞任务 */
        UART_Task();                 /* 串口接收并回显 */
    }
}

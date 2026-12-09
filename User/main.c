#include "stm32f10x.h"
#include "delay.h"
#include "buzzer.h"
#include "buzzer_fsm.h"
#include "led.h"
#include "led_fsm.h"

int main(void)
{
    Delay_Init();                    /* 第 1 步：SysTick 1 ms 时基 */

    Buzzer_Init();                   /* 蜂鸣器 PA8 硬件初始化 */
    BuzzerFSM_Init();                /* 蜂鸣器状态机初始化 */

    LED_Init();                      /* RGB 灯 PB5/PB0/PB1 初始化 */
    LEDFSM_Init();                   /* RGB 灯状态机初始化 */

    /*
     * 蜂鸣器发送 2053 1927 0007 6143，对应“我 想 下 课”。
     * RGB 灯按“红 -> 绿 -> 蓝 -> 白”依次变化。
     */
    BuzzerFSM_Start();
    LEDFSM_Start();

    while (1)
    {
        BuzzerFSM_Task();            /* 蜂鸣器非阻塞任务 */
        LEDFSM_Task();               /* RGB 灯非阻塞任务 */
    }
}

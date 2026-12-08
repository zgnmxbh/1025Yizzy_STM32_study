#include "stm32f10x.h"
#include "delay.h"
#include "buzzer.h"
#include "buzzer_fsm.h"

int main(void)
{
    Delay_Init();                    /* 第 1 步：SysTick 1 ms 时基 */

    Buzzer_Init();                   /* 第 2 步：PA8 硬件初始化，默认静音 */
    BuzzerFSM_Init();                /* 第 3 步：状态机初始化 */

    /*
     * 第 4 步：启动状态机。
     * 节奏写在 buzzer_fsm.c 的 s_pattern[] 里：
     *   响 400 ms，停 500 ms
     *   响 400 ms，停 500 ms
     *   响 800 ms，停 3000 ms
     * 播完后自动从第一声重新循环。
     */
    BuzzerFSM_Start();

    while (1)
    {
        BuzzerFSM_Task();            /* 第 5 步：反复调用，非阻塞 */
    }
}

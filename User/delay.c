#include "delay.h"

/*
 * 非中断版时基：
 * SysTick 只作为一个 1 ms 的向下计数器运行，不开启 TICKINT。
 * 主循环 / Delay_a() 主动读取 COUNTFLAG，每满 1 ms 给 s_ms_tick 加 1。
 */
static volatile uint32_t s_ms_tick = 0U;

void Delay_Init(void)
{
    uint32_t reload;

    SystemCoreClockUpdate();                 /* 72 MHz -> 72000000 */

    reload = SystemCoreClock / 1000U;        /* 每 1 ms 的计数值 */
    if (reload == 0U)
    {
        reload = 1U;
    }

    SysTick->CTRL = 0U;                      /* 先停止 SysTick */
    SysTick->LOAD = reload - 1U;             /* 1 ms 重装载值 */
    SysTick->VAL  = 0U;                      /* 清当前计数和 COUNTFLAG */

    /*
     * 使用 HCLK 作为 SysTick 时钟。
     * 只使能 ENABLE，不设置 TICKINT，所以不会进入 SysTick_Handler。
     */
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_ENABLE_Msk;

    s_ms_tick = 0U;
}

/* 主动查询 SysTick 是否满 1 ms；读 CTRL 会清 COUNTFLAG */
static void Delay_Poll(void)
{
    if ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) != 0U)
    {
        s_ms_tick++;
    }
}

uint32_t Delay_GetTick(void)
{
    Delay_Poll();
    return s_ms_tick;
}

/* 阻塞延时：Delay_a(100) 即 100 ms，等待期间仍靠主动查询计时 */
void Delay_a(uint32_t ms)
{
    uint32_t start = Delay_GetTick();

    while ((uint32_t)(Delay_GetTick() - start) < ms)
    {
    }
}

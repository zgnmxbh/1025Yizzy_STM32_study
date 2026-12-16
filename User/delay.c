#include "delay.h"

/* 由 SysTick 中断每 1 ms 加 1，volatile 防止编译器优化 */
static volatile uint32_t s_ms_tick = 0U;

void Delay_Init(void)
{
    SystemCoreClockUpdate();                 /* 确认系统时钟，72 MHz 时为 72000000 */

    /*
     * SystemCoreClock / 1000 = 每 1 ms 的计数值。
     * 72 MHz -> 72000，远小于 SysTick 的 24 位重装载上限。
     */
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U)
    {
        while (1)                            /* 配置失败，停在这里便于调试 */
        {
        }
    }
}

/* SysTick 中断服务函数：只做计数，越短越好 */
void SysTick_Handler(void)
{
    s_ms_tick++;
}

uint32_t Delay_GetTick(void)
{
    return s_ms_tick;
}

/* 阻塞延时：Delay_a(100) 即 100 ms */
void Delay_a(uint32_t ms)
{
    uint32_t start = s_ms_tick;

    /* 无符号减法，tick 计数回绕后仍然正确 */
    while ((uint32_t)(s_ms_tick - start) < ms)
    {
    }
}

/*
 * 微秒延时：直接观察 SysTick 的当前计数值。
 * 不额外增加定时器，也不使用 DWT；72 MHz 时 1 us = 72 个 SysTick 时钟。
 */
void Delay_us(uint32_t us)
{
    uint32_t ticks = us * (SystemCoreClock / 1000000U);
    uint32_t elapsed = 0U;
    uint32_t last = SysTick->VAL;
    uint32_t now;

    while (elapsed < ticks)
    {
        now = SysTick->VAL;

        if (now <= last)
        {
            elapsed += (last - now);
        }
        else
        {
            /* SysTick 从 0 重装载到 LOAD，跨过了一次 1 ms 边界 */
            elapsed += last + (SysTick->LOAD - now) + 1U;
        }

        last = now;
    }
}

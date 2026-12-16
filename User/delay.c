#include "delay.h"
#include "FreeRTOS.h"
#include "task.h"

void Delay_Init(void)
{
    SystemCoreClockUpdate();                 /* 确认系统时钟 */
}

uint32_t Delay_GetTick(void)
{
    if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED)
    {
        return 0U;
    }

    return (uint32_t)xTaskGetTickCount();
}

/*
 * 调度器运行时用 vTaskDelay 让出 CPU；
 * 调度器启动前只有极少数初始化代码可能调用，使用简单忙等。
 */
void Delay_a(uint32_t ms)
{
    volatile uint32_t i;

    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
    {
        vTaskDelay(pdMS_TO_TICKS(ms));
        return;
    }

    while (ms > 0U)
    {
        for (i = 0U; i < (SystemCoreClock / 4000U); i++)
        {
        }
        ms--;
    }
}

/*
 * 微秒延时：直接观察 SysTick 的当前计数值。
 * 调用时 FreeRTOS 已经启动 SysTick，1 ms 重装载一次。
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

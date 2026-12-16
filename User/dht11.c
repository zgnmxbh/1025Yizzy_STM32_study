#include "dht11.h"
#include "delay.h"

/* 拉低数据线 */
static void DHT11_SetLow(void)
{
    GPIO_ResetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN);
}

/* 释放数据线，由外部上拉电阻拉高 */
static void DHT11_Release(void)
{
    GPIO_SetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN);
}

/*
 * 等待数据线变成指定电平。
 * timeout_us 约等于超时微秒数，返回 0 表示超时。
 */
static uint8_t DHT11_WaitLevel(uint8_t level, uint16_t timeout_us)
{
    while (GPIO_ReadInputDataBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN) != level)
    {
        if (timeout_us == 0U)
        {
            return 0U;
        }

        timeout_us--;
        Delay_us(1U);
    }

    return 1U;
}

void DHT11_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);

    /*
     * 开漏输出：写 0 时拉低，写 1 时释放总线。
     * 读输入数据寄存器可以得到总线实际电平。
     */
    gpio.GPIO_Pin   = DHT11_GPIO_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_OD;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_GPIO_PORT, &gpio);

    DHT11_Release();
}

uint8_t DHT11_Read(uint8_t *temp, uint8_t *humi)
{
    uint8_t data[5] = {0U, 0U, 0U, 0U, 0U};
    uint8_t i;

    DHT11_Release();
    Delay_a(1U);

    /* 主机拉低至少 18 ms，然后释放总线 */
    DHT11_SetLow();
    Delay_a(20U);
    DHT11_Release();

    /* 等待 DHT11 的 80 us 低电平响应 */
    if (DHT11_WaitLevel(0U, 200U) == 0U)
    {
        return 1U;
    }

    /* 等待 DHT11 的 80 us 高电平响应 */
    if (DHT11_WaitLevel(1U, 200U) == 0U)
    {
        return 2U;
    }

    /* 等待第一位的 50 us 低电平 */
    if (DHT11_WaitLevel(0U, 200U) == 0U)
    {
        return 3U;
    }

    /* 读取 40 位数据，高位在前 */
    for (i = 0U; i < 40U; i++)
    {
        if (DHT11_WaitLevel(1U, 200U) == 0U)
        {
            return 4U;
        }

        /* 高电平持续 26~28 us 表示 0，约 70 us 表示 1 */
        Delay_us(40U);

        data[i / 8U] <<= 1;
        if (GPIO_ReadInputDataBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN) != 0U)
        {
            data[i / 8U] |= 1U;
        }

        if (DHT11_WaitLevel(0U, 200U) == 0U)
        {
            return 5U;
        }
    }

    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4])
    {
        return 6U;
    }

    *humi = data[0];
    *temp = data[2];

    return 0U;
}

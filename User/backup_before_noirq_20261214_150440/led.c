#include "led.h"

/*
 * RGB 灯是共阳极，低电平点亮。
 * on != 0 时输出低电平，on == 0 时输出高电平。
 */
static void LED_Write(GPIO_TypeDef *port, uint16_t pin, uint8_t on)
{
    if (on != 0U)
    {
        GPIO_ResetBits(port, pin);
    }
    else
    {
        GPIO_SetBits(port, pin);
    }
}

void LED_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(LED_GPIO_CLK, ENABLE);

    gpio.GPIO_Pin   = LED_R_PIN | LED_G_PIN | LED_B_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_GPIO_PORT, &gpio);

    LED_Off();
}

void LED_Off(void)
{
    /* 共阳极：三个引脚都输出高电平，灯灭 */
    GPIO_SetBits(LED_GPIO_PORT, LED_R_PIN | LED_G_PIN | LED_B_PIN);
}

void LED_Red(void)
{
    LED_Off();
    LED_Write(LED_GPIO_PORT, LED_R_PIN, 1U);
}

void LED_Green(void)
{
    LED_Off();
    LED_Write(LED_GPIO_PORT, LED_G_PIN, 1U);
}

void LED_Blue(void)
{
    LED_Off();
    LED_Write(LED_GPIO_PORT, LED_B_PIN, 1U);
}

void LED_White(void)
{
    /* 三色同时点亮，混合成白色 */
    LED_Write(LED_GPIO_PORT, LED_R_PIN, 1U);
    LED_Write(LED_GPIO_PORT, LED_G_PIN, 1U);
    LED_Write(LED_GPIO_PORT, LED_B_PIN, 1U);
}

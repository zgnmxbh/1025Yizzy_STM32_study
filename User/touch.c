#include "touch.h"
#include "delay.h"

/* 3.2 寸屏模式 6 的 XPT2046 校准系数（野火官方默认值） */
#define TOUCH_DX_X          (-1848L)
#define TOUCH_DX_Y          (66984L)
#define TOUCH_DX_OFFSET     (-12807136L)
#define TOUCH_DY_X          (-84858L)
#define TOUCH_DY_Y          (-805L)
#define TOUCH_DY_OFFSET     (333395386L)

/* 屏幕底部两个按钮的区域 */
#define TOUCH_BTN_Y_MIN     255U
#define TOUCH_BTN_Y_MAX     310U
#define TOUCH_BTN1_X_MIN    10U
#define TOUCH_BTN1_X_MAX    114U
#define TOUCH_BTN2_X_MIN    125U
#define TOUCH_BTN2_X_MAX    229U

static void Touch_Delay(void)
{
    Delay_us(1U);
}

static void Touch_CS_Low(void)
{
    GPIO_ResetBits(GPIOD, GPIO_Pin_13);
}

static void Touch_CS_High(void)
{
    GPIO_SetBits(GPIOD, GPIO_Pin_13);
}

static void Touch_CLK_High(void)
{
    GPIO_SetBits(GPIOE, GPIO_Pin_0);
}

static void Touch_CLK_Low(void)
{
    GPIO_ResetBits(GPIOE, GPIO_Pin_0);
}

static void Touch_MOSI_High(void)
{
    GPIO_SetBits(GPIOE, GPIO_Pin_2);
}

static void Touch_MOSI_Low(void)
{
    GPIO_ResetBits(GPIOE, GPIO_Pin_2);
}

static uint8_t Touch_MISO(void)
{
    return GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_3);
}

static uint8_t Touch_PenIRQ(void)
{
    return GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_4);
}

static uint16_t Touch_ReadADC(uint8_t channel)
{
    uint8_t i;
    uint16_t value = 0U;

    Touch_CS_Low();
    Touch_CLK_Low();
    Touch_MOSI_Low();
    Touch_Delay();

    for (i = 0U; i < 8U; i++)
    {
        if ((channel & 0x80U) != 0U)
        {
            Touch_MOSI_High();
        }
        else
        {
            Touch_MOSI_Low();
        }

        Touch_Delay();
        Touch_CLK_High();
        Touch_Delay();
        Touch_CLK_Low();
        channel <<= 1;
    }

    Touch_MOSI_Low();

    /* 读取 12 位 ADC 值，高位在前 */
    Touch_CLK_High();
    Touch_Delay();

    for (i = 0U; i < 12U; i++)
    {
        Touch_CLK_Low();
        Touch_Delay();
        value <<= 1;
        if (Touch_MISO() != 0U)
        {
            value |= 1U;
        }
        Touch_CLK_High();
        Touch_Delay();
    }

    Touch_CS_High();
    return value;
}

static uint8_t Touch_ReadRaw(uint16_t *raw_x, uint16_t *raw_y)
{
    uint32_t sum_x = 0U;
    uint32_t sum_y = 0U;
    uint8_t count = 0U;
    uint8_t i;

    if (Touch_PenIRQ() != 0U)
    {
        return 0U;
    }

    for (i = 0U; i < 5U; i++)
    {
        if (Touch_PenIRQ() != 0U)
        {
            break;
        }

        sum_x += Touch_ReadADC(0x90U);   /* X 通道 */
        sum_y += Touch_ReadADC(0xD0U);   /* Y 通道 */
        count++;
    }

    if (count == 0U)
    {
        return 0U;
    }

    *raw_x = (uint16_t)(sum_x / count);
    *raw_y = (uint16_t)(sum_y / count);
    return 1U;
}

void Touch_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE, ENABLE);

    /* PE0 时钟、PE2 MOSI：推挽输出 */
    gpio.GPIO_Speed = GPIO_Speed_10MHz;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_2;
    GPIO_Init(GPIOE, &gpio);

    /* PD13 CS：推挽输出 */
    gpio.GPIO_Pin = GPIO_Pin_13;
    GPIO_Init(GPIOD, &gpio);

    /* PE3 MISO、PE4 PENIRQ：上拉输入 */
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Pin  = GPIO_Pin_3 | GPIO_Pin_4;
    GPIO_Init(GPIOE, &gpio);

    Touch_CS_High();
    Touch_CLK_Low();
    Touch_MOSI_Low();
}

uint8_t Touch_GetButton(void)
{
    uint16_t raw_x;
    uint16_t raw_y;
    int32_t x;
    int32_t y;

    if (Touch_ReadRaw(&raw_x, &raw_y) == 0U)
    {
        return 0U;
    }

    x = (TOUCH_DX_X * (int32_t)raw_x + TOUCH_DX_Y * (int32_t)raw_y +
         TOUCH_DX_OFFSET) / 1000000L;
    y = (TOUCH_DY_X * (int32_t)raw_x + TOUCH_DY_Y * (int32_t)raw_y +
         TOUCH_DY_OFFSET) / 1000000L;

    if (x < 0)
    {
        x = 0;
    }
    if (x > 239)
    {
        x = 239;
    }
    if (y < 0)
    {
        y = 0;
    }
    if (y > 319)
    {
        y = 319;
    }

    if ((y >= TOUCH_BTN_Y_MIN) && (y <= TOUCH_BTN_Y_MAX))
    {
        if ((x >= TOUCH_BTN1_X_MIN) && (x <= TOUCH_BTN1_X_MAX))
        {
            return 1U;
        }

        if ((x >= TOUCH_BTN2_X_MIN) && (x <= TOUCH_BTN2_X_MAX))
        {
            return 2U;
        }
    }

    return 0U;
}

#include "key.h"
#include "delay.h"

/* 每个按键的消抖状态 */
typedef struct
{
    GPIO_TypeDef *port;
    uint16_t pin;
    uint8_t last_raw;        /* 上一次读到的原始电平 */
    uint8_t stable;          /* 消抖后的稳定电平 */
    uint32_t change_tick;    /* 原始电平最后一次变化的时刻 */
} KeyState;

static KeyState s_key1 =
{
    KEY1_GPIO_PORT, KEY1_GPIO_PIN, 0U, 0U, 0U
};

static KeyState s_key2 =
{
    KEY2_GPIO_PORT, KEY2_GPIO_PIN, 0U, 0U, 0U
};

/* 初始化一个按键的原始状态，避免上电时误触发 */
static void Key_StateInit(KeyState *key)
{
    key->last_raw = GPIO_ReadInputDataBit(key->port, key->pin);
    key->stable = key->last_raw;
    key->change_tick = Delay_GetTick();
}

/* 返回 1 表示检测到一次新的按下 */
static uint8_t Key_Update(KeyState *key)
{
    uint8_t raw;
    uint32_t now;

    raw = GPIO_ReadInputDataBit(key->port, key->pin);
    now = Delay_GetTick();

    if (raw != key->last_raw)
    {
        key->last_raw = raw;
        key->change_tick = now;
    }

    if ((uint32_t)(now - key->change_tick) < KEY_DEBOUNCE_MS)
    {
        return 0U;
    }

    if (key->stable != key->last_raw)
    {
        key->stable = key->last_raw;

        if (key->stable != 0U)       /* 只处理“按下”这一边 */
        {
            return 1U;
        }
    }

    return 0U;
}

void Key_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC, ENABLE);

    gpio.GPIO_Pin   = KEY1_GPIO_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_IPD;     /* 外部已有 4.7K 下拉，内部再下拉一次 */
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(KEY1_GPIO_PORT, &gpio);

    gpio.GPIO_Pin   = KEY2_GPIO_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_IPD;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(KEY2_GPIO_PORT, &gpio);

    Key_StateInit(&s_key1);
    Key_StateInit(&s_key2);
}

uint8_t Key_Scan(void)
{
    uint8_t events = KEY_EVENT_NONE;

    if (Key_Update(&s_key1) != 0U)
    {
        events |= KEY_EVENT_K1;
    }

    if (Key_Update(&s_key2) != 0U)
    {
        events |= KEY_EVENT_K2;
    }

    return events;
}

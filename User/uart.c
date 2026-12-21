#include "uart.h"
#include "misc.h"

/* 串口接收环形缓冲区，USART1 RX 中断写入，任务读取 */
#define UART_RX_BUFFER_SIZE     64U
#define UART_RX_BUFFER_MASK     (UART_RX_BUFFER_SIZE - 1U)

static volatile uint8_t  s_rx_buffer[UART_RX_BUFFER_SIZE];
static volatile uint16_t s_rx_head = 0U;    /* 中断写入位置 */
static volatile uint16_t s_rx_tail = 0U;    /* 任务读取位置 */

void UART_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    RCC_APB2PeriphClockCmd(UART_GPIO_CLK | UART_USART_CLK, ENABLE);

    /* PA9：复用推挽输出，USART1_TX */
    gpio.GPIO_Pin   = UART_TX_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(UART_GPIO_PORT, &gpio);

    /* PA10：上拉输入，USART1_RX；CH340 空闲时输出高电平 */
    gpio.GPIO_Pin   = UART_RX_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(UART_GPIO_PORT, &gpio);

    usart.USART_BaudRate            = UART_BAUDRATE;
    usart.USART_WordLength          = USART_WordLength_8b;
    usart.USART_StopBits            = USART_StopBits_1;
    usart.USART_Parity              = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;

    USART_Init(UART_USART, &usart);

    /* 清空接收缓冲区并打开 RXNE 中断 */
    s_rx_head = 0U;
    s_rx_tail = 0U;

    USART_ClearITPendingBit(UART_USART, USART_IT_RXNE);
    USART_ITConfig(UART_USART, USART_IT_RXNE, ENABLE);

    /* 中断优先级数值 6，低于 FreeRTOS 的 5，不调用 FreeRTOS API */
    nvic.NVIC_IRQChannel = USART1_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 6U;
    nvic.NVIC_IRQChannelSubPriority = 0U;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_Cmd(UART_USART, ENABLE);
}

void UART_SendByte(uint8_t data)
{
    while (USART_GetFlagStatus(UART_USART, USART_FLAG_TXE) == RESET)
    {
    }

    USART_SendData(UART_USART, (uint16_t)data);
}

void UART_SendString(const char *str)
{
    while (*str != '\0')
    {
        UART_SendByte((uint8_t)*str);
        str++;
    }
}

uint8_t UART_ReadByte(uint8_t *data)
{
    if (s_rx_tail == s_rx_head)
    {
        return 0U;
    }

    *data = s_rx_buffer[s_rx_tail];
    s_rx_tail = (uint16_t)((s_rx_tail + 1U) & UART_RX_BUFFER_MASK);
    return 1U;
}

/* USART1 接收中断：只写入环形缓冲区，不调用 FreeRTOS API */
void USART1_IRQHandler(void)
{
    uint8_t data;
    uint16_t next;

    if (USART_GetITStatus(UART_USART, USART_IT_RXNE) != RESET)
    {
        data = (uint8_t)USART_ReceiveData(UART_USART);

        next = (uint16_t)((s_rx_head + 1U) & UART_RX_BUFFER_MASK);
        if (next != s_rx_tail)
        {
            s_rx_buffer[s_rx_head] = data;
            s_rx_head = next;
        }
    }

    /* 发生溢出时读 DR 清除 ORE，避免影响后续接收 */
    if (USART_GetFlagStatus(UART_USART, USART_FLAG_ORE) != RESET)
    {
        (void)USART_ReceiveData(UART_USART);
    }
}

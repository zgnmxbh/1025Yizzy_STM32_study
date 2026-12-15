#include "uart.h"

void UART_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;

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
    if (USART_GetFlagStatus(UART_USART, USART_FLAG_RXNE) == RESET)
    {
        return 0U;
    }

    *data = (uint8_t)USART_ReceiveData(UART_USART);
    return 1U;
}

void UART_Task(void)
{
    uint8_t data;

    if (UART_ReadByte(&data) != 0U)
    {
        UART_SendByte(data);       /* 收到什么就回发什么 */
    }
}

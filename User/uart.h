#ifndef __UART_H
#define __UART_H

#include "stm32f10x.h"

/*
 * 野火 F103 指南者板载 CH340 串口：
 *   PA9  = USART1_TX
 *   PA10 = USART1_RX
 *
 * 串口参数：115200，8 数据位，1 停止位，无校验，无流控。
 */
#define UART_BAUDRATE       115200U

#define UART_USART          USART1
#define UART_GPIO_PORT      GPIOA
#define UART_GPIO_CLK       RCC_APB2Periph_GPIOA
#define UART_USART_CLK      RCC_APB2Periph_USART1
#define UART_TX_PIN         GPIO_Pin_9
#define UART_RX_PIN         GPIO_Pin_10

/* 初始化 USART1 和 PA9/PA10 */
void UART_Init(void);

/* 发送一个字节（等待发送寄存器空） */
void UART_SendByte(uint8_t data);

/* 发送以 '\0' 结尾的字符串 */
void UART_SendString(const char *str);

/*
 * 非阻塞读取一个字节。
 * 返回 1 表示读到了数据，返回 0 表示当前没有数据。
 */
uint8_t UART_ReadByte(uint8_t *data);

/*
 * 串口任务：把收到的数据原样回发给电脑。
 * 必须在主循环反复调用。
 */
void UART_Task(void);

#endif /* __UART_H */

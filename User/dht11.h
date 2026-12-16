#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"

/*
 * DHT11 数据线接在开发板 DHT11/DS18B20 接口的 PE6。
 * 该接口已有 R27（4.7K）上拉到 3V3。
 */
#define DHT11_GPIO_PORT     GPIOE
#define DHT11_GPIO_CLK      RCC_APB2Periph_GPIOE
#define DHT11_GPIO_PIN      GPIO_Pin_6

/* 初始化 PE6 为开漏输出，并释放总线（高电平） */
void DHT11_Init(void);

/*
 * 读取一次温湿度，阻塞约 25 ms。
 * 返回 0 表示成功，非 0 表示失败：
 *   1/2/3：等待传感器响应超时
 *   4/5  ：等待数据位超时
 *   6    ：校验和错误
 */
uint8_t DHT11_Read(uint8_t *temp, uint8_t *humi);

#endif /* __DHT11_H */

#ifndef __MPU6050_H
#define __MPU6050_H

#include "stm32f10x.h"

/*
 * MPU-6050 使用 PB6/PB7 软件 I2C：
 *   JP5-1  PB6  -> SCL
 *   JP5-2  PB7  -> SDA
 *   地址 AD0=GND 时为 0x68
 *
 * 注意：PB6/PB7 同时连接到板载 AT24C02 EEPROM，
 * EEPROM 地址为 0x50，MPU-6050 地址为 0x68，可以共用 I2C 总线。
 */
typedef struct
{
    int16_t accel_x;
    int16_t accel_y;
    int16_t accel_z;
    int16_t temp_raw;
    int16_t gyro_x;
    int16_t gyro_y;
    int16_t gyro_z;
} MPU6050_Data;

/* 返回 1 成功，0 失败 */
uint8_t MPU6050_Init(void);
uint8_t MPU6050_Read(MPU6050_Data *data);

#endif /* __MPU6050_H */

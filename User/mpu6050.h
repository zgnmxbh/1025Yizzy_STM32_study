#ifndef __MPU6050_H
#define __MPU6050_H

#include "stm32f10x.h"

/*
 * MPU-6050 接在 JP2 上：
 *   JP2-6  PC6  -> SCL
 *   JP2-8  PC7  -> SDA
 *   使用软件 I2C，地址 AD0=GND 时为 0x68
 *
 * 注意：PC6/PC7 同时连接到摄像头接口 JP7，使用 MPU6050 时不要接摄像头。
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

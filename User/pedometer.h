#ifndef __PEDOMETER_H
#define __PEDOMETER_H

#include "mpu6050.h"

typedef struct
{
    uint32_t steps;
    uint32_t last_step_ms;
    int32_t baseline_mg;
    uint16_t settle_samples;
    uint8_t armed;
} Pedometer;

void Pedometer_Init(Pedometer *pedometer);
void Pedometer_Update(Pedometer *pedometer, const MPU6050_Data *data,
                      uint32_t now_ms);
uint32_t Pedometer_GetSteps(const Pedometer *pedometer);

#endif /* __PEDOMETER_H */

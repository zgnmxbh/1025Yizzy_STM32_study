#include "pedometer.h"

/* 约 50 Hz 采样时的参数 */
#define PEDOMETER_SETTLE_SAMPLES       50U     /* 上电先静置约 1 秒 */
#define PEDOMETER_STEP_THRESHOLD_MG    150     /* 高于基线 0.15 g 认为出现脚步峰 */
#define PEDOMETER_REARM_THRESHOLD_MG   50      /* 回落到基线 0.05 g 内重新准备检测 */
#define PEDOMETER_MIN_INTERVAL_MS      250U    /* 两步最短间隔 */

static uint32_t Pedometer_Isqrt(uint32_t n)
{
    uint32_t res = 0U;
    uint32_t bit = 1UL << 30;

    while (bit > n)
    {
        bit >>= 2;
    }

    while (bit != 0U)
    {
        if (n >= (res + bit))
        {
            n -= (res + bit);
            res = (res >> 1) + bit;
        }
        else
        {
            res >>= 1;
        }

        bit >>= 2;
    }

    return res;
}

void Pedometer_Init(Pedometer *pedometer)
{
    pedometer->steps = 0U;
    pedometer->last_step_ms = 0U;
    pedometer->baseline_mg = 1000;       /* 静止时合向量约 1 g */
    pedometer->settle_samples = 0U;
    pedometer->armed = 1U;
}

void Pedometer_Update(Pedometer *pedometer, const MPU6050_Data *data,
                      uint32_t now_ms)
{
    int32_t ax = data->accel_x;
    int32_t ay = data->accel_y;
    int32_t az = data->accel_z;
    uint32_t sum;
    uint32_t mag_raw;
    int32_t mag_mg;
    int32_t delta;
    uint32_t elapsed;

    sum = (uint32_t)(ax * ax) + (uint32_t)(ay * ay) + (uint32_t)(az * az);
    mag_raw = Pedometer_Isqrt(sum);
    mag_mg = (int32_t)((mag_raw * 1000U) / 16384U);   /* ±2 g -> 16384 LSB/g */

    if (pedometer->settle_samples < PEDOMETER_SETTLE_SAMPLES)
    {
        pedometer->settle_samples++;
        pedometer->baseline_mg += (mag_mg - pedometer->baseline_mg) / 16;
        return;
    }

    /* 慢速跟踪重力基线，脚步的快速冲击不会被基线跟上 */
    pedometer->baseline_mg += (mag_mg - pedometer->baseline_mg) / 64;
    delta = mag_mg - pedometer->baseline_mg;

    elapsed = now_ms - pedometer->last_step_ms;

    if (pedometer->armed != 0U)
    {
        if ((delta >= PEDOMETER_STEP_THRESHOLD_MG) &&
            (elapsed >= PEDOMETER_MIN_INTERVAL_MS))
        {
            pedometer->steps++;
            pedometer->last_step_ms = now_ms;
            pedometer->armed = 0U;
        }
    }
    else
    {
        if (delta <= PEDOMETER_REARM_THRESHOLD_MG)
        {
            pedometer->armed = 1U;
        }
    }
}

uint32_t Pedometer_GetSteps(const Pedometer *pedometer)
{
    return pedometer->steps;
}

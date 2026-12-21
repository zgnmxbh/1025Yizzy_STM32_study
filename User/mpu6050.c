#include "mpu6050.h"
#include "delay.h"

#define MPU6050_I2C_ADDR        0x68U

#define MPU6050_REG_SMPLRT_DIV  0x19U
#define MPU6050_REG_CONFIG      0x1AU
#define MPU6050_REG_GYRO_CFG    0x1BU
#define MPU6050_REG_ACCEL_CFG   0x1CU
#define MPU6050_REG_ACCEL_XOUT  0x3BU
#define MPU6050_REG_PWR_MGMT_1  0x6BU
#define MPU6050_REG_WHO_AM_I    0x75U

static void MPU6050_Delay(void)
{
    Delay_us(2U);
}

static void MPU6050_SCL_High(void)
{
    GPIO_SetBits(GPIOC, GPIO_Pin_6);
}

static void MPU6050_SCL_Low(void)
{
    GPIO_ResetBits(GPIOC, GPIO_Pin_6);
}

static void MPU6050_SDA_High(void)
{
    GPIO_SetBits(GPIOC, GPIO_Pin_7);
}

static void MPU6050_SDA_Low(void)
{
    GPIO_ResetBits(GPIOC, GPIO_Pin_7);
}

static uint8_t MPU6050_SDA_Read(void)
{
    return (uint8_t)GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_7);
}

static void MPU6050_I2C_Start(void)
{
    MPU6050_SDA_High();
    MPU6050_SCL_High();
    MPU6050_Delay();

    MPU6050_SDA_Low();
    MPU6050_Delay();
    MPU6050_SCL_Low();
    MPU6050_Delay();
}

static void MPU6050_I2C_Stop(void)
{
    MPU6050_SDA_Low();
    MPU6050_Delay();

    MPU6050_SCL_High();
    MPU6050_Delay();

    MPU6050_SDA_High();
    MPU6050_Delay();
}

/* 返回 1 表示从机 ACK */
static uint8_t MPU6050_I2C_WriteByte(uint8_t data)
{
    uint8_t i;
    uint8_t ack;

    for (i = 0U; i < 8U; i++)
    {
        if ((data & 0x80U) != 0U)
        {
            MPU6050_SDA_High();
        }
        else
        {
            MPU6050_SDA_Low();
        }

        MPU6050_Delay();
        MPU6050_SCL_High();
        MPU6050_Delay();
        MPU6050_SCL_Low();
        data <<= 1;
    }

    MPU6050_SDA_High();
    MPU6050_Delay();
    MPU6050_SCL_High();
    MPU6050_Delay();
    ack = (MPU6050_SDA_Read() == 0U) ? 1U : 0U;

    MPU6050_SCL_Low();
    MPU6050_Delay();

    return ack;
}

/* ack=1 时发送 ACK，ack=0 时发送 NACK */
static uint8_t MPU6050_I2C_ReadByte(uint8_t ack)
{
    uint8_t i;
    uint8_t value = 0U;

    MPU6050_SDA_High();

    for (i = 0U; i < 8U; i++)
    {
        MPU6050_SCL_High();
        MPU6050_Delay();

        value <<= 1;
        if (MPU6050_SDA_Read() != 0U)
        {
            value |= 1U;
        }

        MPU6050_SCL_Low();
        MPU6050_Delay();
    }

    if (ack != 0U)
    {
        MPU6050_SDA_Low();
    }
    else
    {
        MPU6050_SDA_High();
    }

    MPU6050_Delay();
    MPU6050_SCL_High();
    MPU6050_Delay();
    MPU6050_SCL_Low();
    MPU6050_Delay();

    MPU6050_SDA_High();
    return value;
}

static uint8_t MPU6050_WriteReg(uint8_t reg, uint8_t value)
{
    uint8_t ok = 0U;

    MPU6050_I2C_Start();

    if (MPU6050_I2C_WriteByte((uint8_t)(MPU6050_I2C_ADDR << 1)) != 0U)
    {
        if (MPU6050_I2C_WriteByte(reg) != 0U)
        {
            if (MPU6050_I2C_WriteByte(value) != 0U)
            {
                ok = 1U;
            }
        }
    }

    MPU6050_I2C_Stop();
    return ok;
}

static uint8_t MPU6050_ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;
    uint8_t ok = 0U;

    MPU6050_I2C_Start();

    if (MPU6050_I2C_WriteByte((uint8_t)(MPU6050_I2C_ADDR << 1)) != 0U)
    {
        if (MPU6050_I2C_WriteByte(reg) != 0U)
        {
            MPU6050_I2C_Start();

            if (MPU6050_I2C_WriteByte((uint8_t)((MPU6050_I2C_ADDR << 1) | 1U)) != 0U)
            {
                for (i = 0U; i < len; i++)
                {
                    buf[i] = MPU6050_I2C_ReadByte((i + 1U < len) ? 1U : 0U);
                }
                ok = 1U;
            }
        }
    }

    MPU6050_I2C_Stop();
    return ok;
}

static void MPU6050_GPIO_Init(void)
{
    GPIO_InitTypeDef gpio;
    uint8_t i;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);

    MPU6050_SDA_High();
    MPU6050_SCL_High();

    gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    gpio.GPIO_Mode = GPIO_Mode_Out_OD;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &gpio);

    MPU6050_SDA_High();
    MPU6050_SCL_High();
    MPU6050_Delay();

    /* 总线恢复：释放可能被从机拉低的 SDA，然后产生 STOP */
    for (i = 0U; i < 9U; i++)
    {
        MPU6050_SCL_Low();
        MPU6050_Delay();
        MPU6050_SCL_High();
        MPU6050_Delay();
    }

    MPU6050_I2C_Stop();
}

uint8_t MPU6050_Init(void)
{
    uint8_t who = 0U;

    MPU6050_GPIO_Init();

    if (MPU6050_ReadRegs(MPU6050_REG_WHO_AM_I, &who, 1U) == 0U)
    {
        return 0U;
    }

    if (who != 0x68U)
    {
        return 0U;
    }

    if (MPU6050_WriteReg(MPU6050_REG_PWR_MGMT_1, 0x80U) == 0U)
    {
        return 0U;
    }

    Delay_a(100U);   /* 等复位完成 */

    if (MPU6050_WriteReg(MPU6050_REG_PWR_MGMT_1, 0x01U) == 0U)
    {
        return 0U;
    }

    if (MPU6050_WriteReg(MPU6050_REG_SMPLRT_DIV, 0x09U) == 0U)
    {
        return 0U;
    }

    if (MPU6050_WriteReg(MPU6050_REG_CONFIG, 0x03U) == 0U)
    {
        return 0U;
    }

    if (MPU6050_WriteReg(MPU6050_REG_GYRO_CFG, 0x18U) == 0U)   /* ±2000 dps */
    {
        return 0U;
    }

    if (MPU6050_WriteReg(MPU6050_REG_ACCEL_CFG, 0x00U) == 0U)  /* ±2 g */
    {
        return 0U;
    }

    return 1U;
}

uint8_t MPU6050_Read(MPU6050_Data *data)
{
    uint8_t buf[14];

    if (MPU6050_ReadRegs(MPU6050_REG_ACCEL_XOUT, buf, 14U) == 0U)
    {
        return 0U;
    }

    data->accel_x = (int16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    data->accel_y = (int16_t)(((uint16_t)buf[2] << 8) | buf[3]);
    data->accel_z = (int16_t)(((uint16_t)buf[4] << 8) | buf[5]);
    data->temp_raw = (int16_t)(((uint16_t)buf[6] << 8) | buf[7]);
    data->gyro_x = (int16_t)(((uint16_t)buf[8] << 8) | buf[9]);
    data->gyro_y = (int16_t)(((uint16_t)buf[10] << 8) | buf[11]);
    data->gyro_z = (int16_t)(((uint16_t)buf[12] << 8) | buf[13]);

    return 1U;
}

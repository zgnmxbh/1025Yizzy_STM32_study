#include "touch.h"
#include "delay.h"
#include <stdio.h>
#include "uart.h"
#include "fonts.h"
#include "bsp_ili9341_lcd.h"

/* 这块 3.2 寸屏的触摸板与显示方向横向相反，使用模式 6 校准系数 */
#define TOUCH_DX_X          (-1848L)
#define TOUCH_DX_Y          (66984L)
#define TOUCH_DX_OFFSET     (-12807136L)
#define TOUCH_DY_X          (-84858L)
#define TOUCH_DY_Y          (-805L)
#define TOUCH_DY_OFFSET     (333395386L)

static TouchCalibration s_cal =
{
    TOUCH_DX_X, TOUCH_DX_Y, TOUCH_DX_OFFSET,
    TOUCH_DY_X, TOUCH_DY_Y, TOUCH_DY_OFFSET
};

/* 屏幕底部两个按钮的区域 */
#define TOUCH_BTN_Y_MIN     255U
#define TOUCH_BTN_Y_MAX     310U
#define TOUCH_BTN1_X_MIN    10U
#define TOUCH_BTN1_X_MAX    114U
#define TOUCH_BTN2_X_MIN    125U
#define TOUCH_BTN2_X_MAX    229U

static void Touch_Delay(void)
{
    Delay_us(1U);
}

static void Touch_CS_Low(void)
{
    GPIO_ResetBits(GPIOD, GPIO_Pin_13);
}

static void Touch_CS_High(void)
{
    GPIO_SetBits(GPIOD, GPIO_Pin_13);
}

static void Touch_CLK_High(void)
{
    GPIO_SetBits(GPIOE, GPIO_Pin_0);
}

static void Touch_CLK_Low(void)
{
    GPIO_ResetBits(GPIOE, GPIO_Pin_0);
}

static void Touch_MOSI_High(void)
{
    GPIO_SetBits(GPIOE, GPIO_Pin_2);
}

static void Touch_MOSI_Low(void)
{
    GPIO_ResetBits(GPIOE, GPIO_Pin_2);
}

static uint8_t Touch_MISO(void)
{
    return GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_3);
}

static uint8_t Touch_PenIRQ(void)
{
    return GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_4);
}

static uint16_t Touch_ReadADC(uint8_t channel)
{
    uint8_t i;
    uint16_t value = 0U;

    Touch_CS_Low();
    Touch_CLK_Low();
    Touch_MOSI_Low();
    Touch_Delay();

    for (i = 0U; i < 8U; i++)
    {
        if ((channel & 0x80U) != 0U)
        {
            Touch_MOSI_High();
        }
        else
        {
            Touch_MOSI_Low();
        }

        Touch_Delay();
        Touch_CLK_High();
        Touch_Delay();
        Touch_CLK_Low();
        channel <<= 1;
    }

    Touch_MOSI_Low();

    /* 读取 12 位 ADC 值，高位在前 */
    Touch_CLK_High();
    Touch_Delay();

    for (i = 0U; i < 12U; i++)
    {
        Touch_CLK_Low();
        Touch_Delay();
        value <<= 1;
        if (Touch_MISO() != 0U)
        {
            value |= 1U;
        }
        Touch_CLK_High();
        Touch_Delay();
    }

    Touch_CS_High();
    return value;
}

static uint8_t Touch_ReadRaw(uint16_t *raw_x, uint16_t *raw_y)
{
    uint32_t sum_x = 0U;
    uint32_t sum_y = 0U;
    uint8_t count = 0U;
    uint8_t i;

    if (Touch_PenIRQ() != 0U)
    {
        return 0U;
    }

    for (i = 0U; i < 5U; i++)
    {
        if (Touch_PenIRQ() != 0U)
        {
            break;
        }

        sum_x += Touch_ReadADC(0x90U);   /* X 通道 */
        sum_y += Touch_ReadADC(0xD0U);   /* Y 通道 */
        count++;
    }

    if (count == 0U)
    {
        return 0U;
    }

    *raw_x = (uint16_t)(sum_x / count);
    *raw_y = (uint16_t)(sum_y / count);
    return 1U;
}

void Touch_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE, ENABLE);

    /* PE0 时钟、PE2 MOSI：推挽输出 */
    gpio.GPIO_Speed = GPIO_Speed_10MHz;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_2;
    GPIO_Init(GPIOE, &gpio);

    /* PD13 CS：推挽输出 */
    gpio.GPIO_Pin = GPIO_Pin_13;
    GPIO_Init(GPIOD, &gpio);

    /* PE3 MISO、PE4 PENIRQ：上拉输入 */
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Pin  = GPIO_Pin_3 | GPIO_Pin_4;
    GPIO_Init(GPIOE, &gpio);

    Touch_CS_High();
    Touch_CLK_Low();
    Touch_MOSI_Low();
}

uint8_t Touch_GetPoint(uint16_t *raw_x, uint16_t *raw_y,
                       int32_t *x, int32_t *y)
{
    uint16_t rx;
    uint16_t ry;
    int32_t px;
    int32_t py;

    if (Touch_ReadRaw(&rx, &ry) == 0U)
    {
        return 0U;
    }

    px = (int32_t)(((int64_t)s_cal.x_rx * (int64_t)rx +
                    (int64_t)s_cal.x_ry * (int64_t)ry +
                    (int64_t)s_cal.x_offset) / 1000000LL);
    py = (int32_t)(((int64_t)s_cal.y_rx * (int64_t)rx +
                    (int64_t)s_cal.y_ry * (int64_t)ry +
                    (int64_t)s_cal.y_offset) / 1000000LL);

    if (px < 0)
    {
        px = 0;
    }
    if (px > 239)
    {
        px = 239;
    }
    if (py < 0)
    {
        py = 0;
    }
    if (py > 319)
    {
        py = 319;
    }

    *raw_x = rx;
    *raw_y = ry;
    *x = px;
    *y = py;
    return 1U;
}

uint8_t Touch_ReadRawPoint(uint16_t *raw_x, uint16_t *raw_y)
{
    return Touch_ReadRaw(raw_x, raw_y);
}

void Touch_SetCalibration(const TouchCalibration *calibration)
{
    if (calibration != 0)
    {
        s_cal = *calibration;
    }
}

uint8_t Touch_GetButton(void)
{
    uint16_t raw_x;
    uint16_t raw_y;
    int32_t x;
    int32_t y;

    if (Touch_GetPoint(&raw_x, &raw_y, &x, &y) == 0U)
    {
        return 0U;
    }

    if ((y >= TOUCH_BTN_Y_MIN) && (y <= TOUCH_BTN_Y_MAX))
    {
        if ((x >= TOUCH_BTN1_X_MIN) && (x <= TOUCH_BTN1_X_MAX))
        {
            return 1U;
        }

        if ((x >= TOUCH_BTN2_X_MIN) && (x <= TOUCH_BTN2_X_MAX))
        {
            return 2U;
        }
    }

    return 0U;
}


/* ---- Boot-time 4x3-point touch calibration (moved here so the
 * existing Keil project always links it; no extra project file is needed). ---- */

#define CAL_COLS          4U
#define CAL_ROWS          3U
#define CAL_COUNT         (CAL_COLS * CAL_ROWS)
#define CAL_MAX_ERROR     20.0
#define CAL_SCALE         1000000.0

static const uint16_t s_target_x[CAL_COUNT] =
{
    24U, 88U, 152U, 216U,
    24U, 88U, 152U, 216U,
    24U, 88U, 152U, 216U,
};

static const uint16_t s_target_y[CAL_COUNT] =
{
    64U, 64U, 64U, 64U,
    160U, 160U, 160U, 160U,
    256U, 256U, 256U, 256U,
};

static double Cal_Abs(double value)
{
    return (value < 0.0) ? -value : value;
}

static void Cal_DrawGrid(uint8_t current)
{
    char line[24];
    uint8_t i;
    uint16_t x;
    uint16_t y;
    uint16_t color;

    LCD_SetColors(WHITE, BLACK);
    ILI9341_Clear(0U, 0U, 240U, 320U);
    LCD_SetFont(&Font8x16);

    LCD_SetColors(WHITE, BLACK);
    ILI9341_DispString_EN(8U, 8U, "TOUCH CALIBRATION");
    ILI9341_DispString_EN(8U, 26U, "TOUCH THE RED POINT IN ORDER");
    sprintf(line, "POINT %u / 12", (unsigned)(current + 1U));
    LCD_SetColors(YELLOW, BLACK);
    ILI9341_DispString_EN(8U, 42U, line);

    for (i = 0U; i < CAL_COUNT; i++)
    {
        x = s_target_x[i];
        y = s_target_y[i];
        if (i < current)
        {
            color = GREEN;
        }
        else if (i == current)
        {
            color = RED;
        }
        else
        {
            color = 0x8410U;
        }

        LCD_SetColors(color, color);
        if (i == current)
        {
            ILI9341_DrawRectangle((uint16_t)(x - 6U), (uint16_t)(y - 6U), 13U, 13U, 1U);
            LCD_SetColors(YELLOW, YELLOW);
            ILI9341_DrawRectangle((uint16_t)(x - 9U), (uint16_t)(y - 9U), 19U, 19U, 0U);
        }
        else
        {
            ILI9341_DrawRectangle((uint16_t)(x - 3U), (uint16_t)(y - 3U), 7U, 7U, 1U);
        }
    }
}

static uint8_t Cal_ReadPoint(uint16_t *raw_x, uint16_t *raw_y)
{
    uint16_t rx;
    uint16_t ry;
    uint32_t sum_x = 0U;
    uint32_t sum_y = 0U;
    uint8_t count = 0U;
    uint8_t i;

    /* 等待这次按下，并等信号稳定后再取平均。 */
    while (Touch_ReadRawPoint(&rx, &ry) == 0U)
    {
        Delay_a(5U);
    }
    Delay_a(25U);

    for (i = 0U; i < 5U; i++)
    {
        if (Touch_ReadRawPoint(&rx, &ry) != 0U)
        {
            sum_x += rx;
            sum_y += ry;
            count++;
        }
        Delay_a(8U);
    }

    if (count == 0U)
    {
        return 0U;
    }

    while (Touch_ReadRawPoint(&rx, &ry) != 0U)
    {
        Delay_a(5U);
    }

    *raw_x = (uint16_t)(sum_x / count);
    *raw_y = (uint16_t)(sum_y / count);
    Delay_a(40U);
    return 1U;
}

static uint8_t Cal_Fit(const uint16_t *raw_x, const uint16_t *raw_y,
                       TouchCalibration *cal)
{
    double m[3][3];
    double b[3][2];
    double a[3][5];
    double v;
    double ex;
    double ey;
    uint8_t i;
    uint8_t j;
    uint8_t col;
    uint8_t row;
    uint8_t pivot_row;
    double pivot;

    for (i = 0U; i < 3U; i++)
    {
        for (j = 0U; j < 3U; j++) m[i][j] = 0.0;
        b[i][0] = 0.0;
        b[i][1] = 0.0;
    }

    for (i = 0U; i < CAL_COUNT; i++)
    {
        double rx = (double)raw_x[i];
        double ry = (double)raw_y[i];
        double sx = (double)s_target_x[i];
        double sy = (double)s_target_y[i];

        m[0][0] += rx * rx;
        m[0][1] += rx * ry;
        m[0][2] += rx;
        m[1][1] += ry * ry;
        m[1][2] += ry;
        m[2][2] += 1.0;

        b[0][0] += rx * sx;
        b[1][0] += ry * sx;
        b[2][0] += sx;
        b[0][1] += rx * sy;
        b[1][1] += ry * sy;
        b[2][1] += sy;
    }

    m[1][0] = m[0][1];
    m[2][0] = m[0][2];
    m[2][1] = m[1][2];

    for (i = 0U; i < 3U; i++)
    {
        for (j = 0U; j < 3U; j++) a[i][j] = m[i][j];
        a[i][3] = b[i][0];
        a[i][4] = b[i][1];
    }

    /* Gauss-Jordan 解 3x3 正规方程（右边两列分别对应 x 和 y 坐标）。 */
    for (col = 0U; col < 3U; col++)
    {
        pivot_row = col;
        for (row = (uint8_t)(col + 1U); row < 3U; row++)
        {
            if (Cal_Abs(a[row][col]) > Cal_Abs(a[pivot_row][col]))
            {
                pivot_row = row;
            }
        }
        if (Cal_Abs(a[pivot_row][col]) < 1.0e-9)
        {
            return 0U;
        }
        if (pivot_row != col)
        {
            for (j = col; j < 5U; j++)
            {
                v = a[col][j];
                a[col][j] = a[pivot_row][j];
                a[pivot_row][j] = v;
            }
        }

        pivot = a[col][col];
        for (j = col; j < 5U; j++)
        {
            a[col][j] /= pivot;
        }

        for (row = 0U; row < 3U; row++)
        {
            if (row != col)
            {
                v = a[row][col];
                for (j = col; j < 5U; j++)
                {
                    a[row][j] -= v * a[col][j];
                }
            }
        }
    }

    /* 检查 12 个点拟合残差；如果有明显错点就重新校准。 */
    for (i = 0U; i < CAL_COUNT; i++)
    {
        ex = a[0][3] * (double)raw_x[i] + a[1][3] * (double)raw_y[i] + a[2][3]
             - (double)s_target_x[i];
        ey = a[0][4] * (double)raw_x[i] + a[1][4] * (double)raw_y[i] + a[2][4]
             - (double)s_target_y[i];
        if ((Cal_Abs(ex) > CAL_MAX_ERROR) || (Cal_Abs(ey) > CAL_MAX_ERROR))
        {
            return 0U;
        }
    }

    for (i = 0U; i < 3U; i++)
    {
        if ((Cal_Abs(a[i][3] * CAL_SCALE) > 1000000000.0) ||
            (Cal_Abs(a[i][4] * CAL_SCALE) > 1000000000.0))
        {
            return 0U;
        }
    }

    cal->x_rx = (int32_t)(a[0][3] * CAL_SCALE);
    cal->x_ry = (int32_t)(a[1][3] * CAL_SCALE);
    cal->x_offset = (int32_t)(a[2][3] * CAL_SCALE);
    cal->y_rx = (int32_t)(a[0][4] * CAL_SCALE);
    cal->y_ry = (int32_t)(a[1][4] * CAL_SCALE);
    cal->y_offset = (int32_t)(a[2][4] * CAL_SCALE);
    return 1U;
}

static void Cal_ShowFailed(void)
{
    LCD_SetColors(WHITE, BLACK);
    ILI9341_Clear(0U, 0U, 240U, 320U);
    LCD_SetFont(&Font8x16);
    LCD_SetColors(RED, BLACK);
    ILI9341_DispString_EN(8U, 100U, "CALIBRATION FAILED");
    LCD_SetColors(WHITE, BLACK);
    ILI9341_DispString_EN(8U, 128U, "TOUCH SCREEN TO RETRY");
}

void TouchCalibration_Run(void)
{
    uint16_t raw_x[CAL_COUNT];
    uint16_t raw_y[CAL_COUNT];
    uint16_t rx;
    uint16_t ry;
    uint8_t i;
    char line[24];
    TouchCalibration cal;

    for (;;)
    {
        UART_SendString("Touch calibration: touch 12 points\r\n");
        for (i = 0U; i < CAL_COUNT; i++)
        {
            Cal_DrawGrid(i);
            while (Cal_ReadPoint(&raw_x[i], &raw_y[i]) == 0U)
            {
                /* If the finger was lifted during sampling, wait for it again. */
            }
            sprintf((char *)line, "CAL %u/12\r\n", (unsigned)(i + 1U));
            UART_SendString((char *)line);
        }

        if (Cal_Fit(raw_x, raw_y, &cal) != 0U)
        {
            Touch_SetCalibration(&cal);
            UART_SendString("CAL OK\r\n");
            LCD_SetColors(WHITE, BLACK);
            ILI9341_Clear(0U, 0U, 240U, 320U);
            LCD_SetFont(&Font8x16);
            LCD_SetColors(GREEN, BLACK);
            ILI9341_DispString_EN(8U, 140U, "CALIBRATION OK");
            Delay_a(700U);
            return;
        }

        UART_SendString("CAL FAIL\r\n");
        Cal_ShowFailed();
        while (Touch_ReadRawPoint(&rx, &ry) == 0U)
        {
            Delay_a(10U);
        }
        while (Touch_ReadRawPoint(&rx, &ry) != 0U)
        {
            Delay_a(10U);
        }
        Delay_a(50U);
    }
}

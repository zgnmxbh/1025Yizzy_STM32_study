#include "touch_cal.h"

#include "bsp_ili9341_lcd.h"
#include "fonts.h"
#include "touch.h"
#include "delay.h"
#include "uart.h"

#include <stdio.h>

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

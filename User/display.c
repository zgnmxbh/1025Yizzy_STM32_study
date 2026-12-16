#include "display.h"
#include "bsp_ili9341_lcd.h"
#include "fonts.h"

void Display_Init(void)
{
    ILI9341_Init();

    LCD_SetColors(WHITE, BLACK);
    ILI9341_Clear(0U, 0U, LCD_X_LENGTH, LCD_Y_LENGTH);

    LCD_SetFont(&Font16x24);

    ILI9341_DispString_EN(10U, 20U, "DHT11");
    ILI9341_DispString_EN(10U, 80U, "Temp:");
    ILI9341_DispString_EN(10U, 130U, "Humi:");
}

void Display_ShowDHT11(uint8_t temp, uint8_t humi, uint8_t valid)
{
    char tbuf[5];
    char hbuf[5];

    if (valid != 0U)
    {
        LCD_SetColors(WHITE, BLACK);

        tbuf[0] = (char)('0' + (temp / 10U));
        tbuf[1] = (char)('0' + (temp % 10U));
        tbuf[2] = ' ';
        tbuf[3] = 'C';
        tbuf[4] = '\0';

        hbuf[0] = (char)('0' + (humi / 10U));
        hbuf[1] = (char)('0' + (humi % 10U));
        hbuf[2] = ' ';
        hbuf[3] = '%';
        hbuf[4] = '\0';
    }
    else
    {
        LCD_SetColors(RED, BLACK);

        tbuf[0] = '-';
        tbuf[1] = '-';
        tbuf[2] = ' ';
        tbuf[3] = 'C';
        tbuf[4] = '\0';

        hbuf[0] = '-';
        hbuf[1] = '-';
        hbuf[2] = ' ';
        hbuf[3] = '%';
        hbuf[4] = '\0';
    }

    ILI9341_DispString_EN(100U, 80U, tbuf);
    ILI9341_DispString_EN(100U, 130U, hbuf);
}

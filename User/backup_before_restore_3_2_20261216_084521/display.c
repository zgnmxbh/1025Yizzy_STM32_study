#include "display.h"
#include "ra8875.h"

void Display_Init(void)
{
    RA8875_Init();

    RA8875_SetTextColor(RA8875_WHITE, RA8875_BLACK);
    RA8875_SetTextSize(1U);

    RA8875_DispString(40U, 40U, "DHT11");
    RA8875_DispString(40U, 140U, "Temp:");
    RA8875_DispString(40U, 220U, "Humi:");
}

void Display_ShowDHT11(uint8_t temp, uint8_t humi, uint8_t valid)
{
    char tbuf[5];
    char hbuf[5];

    if (valid != 0U)
    {
        RA8875_SetTextColor(RA8875_WHITE, RA8875_BLACK);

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
        RA8875_SetTextColor(RA8875_RED, RA8875_BLACK);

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

    RA8875_DispString(200U, 140U, tbuf);
    RA8875_DispString(200U, 220U, hbuf);
}

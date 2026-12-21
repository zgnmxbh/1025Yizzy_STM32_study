#include "display.h"
#include "bsp_ili9341_lcd.h"
#include "fonts.h"
#include "font_cn16.h"
#include "esp8266.h"

#define VALUE_X             60U
#define VALUE_TEMP_Y        90U
#define VALUE_HUMI_Y        140U
#define VALUE_STEP_Y        190U
#define BTN_Y               260U
#define BTN_WIDTH           105U
#define BTN_HEIGHT          45U
#define BTN_LEFT_X          10U
#define BTN_RIGHT_X         125U

/* 中文字符串用 Unicode 码点数组表示，避免依赖源文件编码 */
static const uint16_t s_title_cn_c[] = {0x6E29U, 0x6E7FU, 0x5EA6U};         /* 温湿度 */
static const uint16_t s_title_cn_f[] = {0x534EU, 0x6C0FU, 0x5EA6U};         /* 华氏度 */
static const uint16_t s_label_temp[] = {0x6E29U, 0x5EA6U};                   /* 温度 */
static const uint16_t s_label_humi[] = {0x6E7FU, 0x5EA6U};                   /* 湿度 */
static const uint16_t s_label_steps[] = {0x6B65U, 0x6570U};                  /* 步数 */
static const uint16_t s_btn_cn[] = {0x4E2DU, 0x6587U};                       /* 中文 */
static const uint16_t s_btn_f[] = {0x534EU, 0x6C0FU};                        /* 华氏 */

static void Display_DrawCN(uint16_t x, uint16_t y, const uint16_t *chars,
                           uint8_t count, uint16_t fore, uint16_t back)
{
    uint8_t i;
    const uint8_t *glyph;

    for (i = 0U; i < count; i++)
    {
        glyph = CN_Font_GetGlyph(chars[i]);
        if (glyph != 0)
        {
            ILI9341_DrawBitmap16x16((uint16_t)(x + i * 16U), y, glyph, fore, back);
        }
    }
}

static void Display_DrawButton(uint16_t x, const uint16_t *label, uint8_t active)
{
    uint16_t bg_color = (active != 0U) ? 0x07E0U : 0x4208U;   /* 绿色 / 深灰 */
    uint16_t text_color = (active != 0U) ? BLACK : WHITE;

    LCD_SetColors(bg_color, bg_color);
    ILI9341_DrawRectangle(x, BTN_Y, BTN_WIDTH, BTN_HEIGHT, 1U);

    LCD_SetColors(WHITE, bg_color);
    ILI9341_DrawRectangle(x, BTN_Y, BTN_WIDTH, BTN_HEIGHT, 0U);

    Display_DrawCN((uint16_t)(x + 36U), (uint16_t)(BTN_Y + 14U),
                   label, 2U, text_color, bg_color);
}

static uint8_t Display_FormatValue(char *buf, uint16_t value, char unit)
{
    uint8_t n = 0U;

    if (value >= 100U)
    {
        buf[n++] = (char)('0' + (value / 100U));
        value %= 100U;
    }

    if ((value >= 10U) || (n > 0U))
    {
        buf[n++] = (char)('0' + (value / 10U));
    }

    buf[n++] = (char)('0' + (value % 10U));
    buf[n++] = ' ';
    buf[n++] = unit;
    buf[n] = '\0';

    return n;
}

static void Display_FormatSteps(char *buf, uint32_t steps)
{
    char tmp[10];
    uint8_t n = 0U;
    uint8_t i;

    if (steps == 0U)
    {
        buf[0] = '0';
        buf[1] = '\0';
        return;
    }

    while ((steps > 0U) && (n < 10U))
    {
        tmp[n++] = (char)('0' + (steps % 10U));
        steps /= 10U;
    }

    for (i = 0U; i < n; i++)
    {
        buf[i] = tmp[n - 1U - i];
    }
    buf[n] = '\0';
}

void Display_Init(void)
{
    ILI9341_Init();
    LCD_SetColors(WHITE, BLACK);
    ILI9341_Clear(0U, 0U, LCD_X_LENGTH, LCD_Y_LENGTH);
}

void Display_DrawFrame(uint8_t language, uint8_t unit)
{
    LCD_SetColors(WHITE, BLACK);
    ILI9341_Clear(0U, 0U, LCD_X_LENGTH, LCD_Y_LENGTH);

    LCD_SetFont(&Font8x16);

    if (language == DISPLAY_LANG_CN)
    {
        if (unit == DISPLAY_UNIT_F)
        {
            Display_DrawCN(10U, 20U, s_title_cn_f, 3U, WHITE, BLACK);
        }
        else
        {
            Display_DrawCN(10U, 20U, s_title_cn_c, 3U, WHITE, BLACK);
        }

        ILI9341_DispString_EN(10U, 50U, "DHT11");

        Display_DrawCN(10U, VALUE_TEMP_Y, s_label_temp, 2U, WHITE, BLACK);
        Display_DrawCN(10U, VALUE_HUMI_Y, s_label_humi, 2U, WHITE, BLACK);
        Display_DrawCN(10U, VALUE_STEP_Y, s_label_steps, 2U, WHITE, BLACK);
    }
    else
    {
        if (unit == DISPLAY_UNIT_F)
        {
            ILI9341_DispString_EN(10U, 20U, "Fahrenheit");
            ILI9341_DispString_EN(10U, 50U, "DHT11");
        }
        else
        {
            ILI9341_DispString_EN(10U, 20U, "DHT11");
        }

        ILI9341_DispString_EN(10U, VALUE_TEMP_Y, "Temp:");
        ILI9341_DispString_EN(10U, VALUE_HUMI_Y, "Humi:");
        ILI9341_DispString_EN(10U, VALUE_STEP_Y, "Steps:");
    }

    /* “中文”表示当前语言状态，“华氏”表示当前温度单位状态 */
    Display_DrawButton(BTN_LEFT_X, s_btn_cn,
                       (language == DISPLAY_LANG_CN) ? 1U : 0U);
    Display_DrawButton(BTN_RIGHT_X, s_btn_f,
                       (unit == DISPLAY_UNIT_F) ? 1U : 0U);
}

void Display_DrawValues(uint8_t language, uint8_t unit,
                        uint8_t temp, uint8_t humi, uint8_t valid,
                        uint32_t steps)
{
    char tbuf[8];
    char hbuf[8];
    char sbuf[12];
    uint16_t show_temp = temp;
    char temp_unit = 'C';

    (void)language;

    if (unit == DISPLAY_UNIT_F)
    {
        temp_unit = 'F';
    }

    LCD_SetColors(WHITE, BLACK);
    ILI9341_Clear(VALUE_X, VALUE_TEMP_Y, 100U, 16U);
    ILI9341_Clear(VALUE_X, VALUE_HUMI_Y, 100U, 16U);
    ILI9341_Clear(VALUE_X, VALUE_STEP_Y, 100U, 16U);
    LCD_SetFont(&Font8x16);

    if (valid == 0U)
    {
        LCD_SetColors(RED, BLACK);

        tbuf[0] = '-';
        tbuf[1] = '-';
        tbuf[2] = ' ';
        tbuf[3] = temp_unit;
        tbuf[4] = '\0';

        hbuf[0] = '-';
        hbuf[1] = '-';
        hbuf[2] = ' ';
        hbuf[3] = '%';
        hbuf[4] = '\0';
    }
    else
    {
        LCD_SetColors(WHITE, BLACK);

        if (unit == DISPLAY_UNIT_F)
        {
            show_temp = (uint16_t)(((uint16_t)temp * 9U) / 5U + 32U);
        }

        (void)Display_FormatValue(tbuf, show_temp, temp_unit);
        (void)Display_FormatValue(hbuf, humi, '%');
    }

    ILI9341_DispString_EN(VALUE_X, VALUE_TEMP_Y, tbuf);
    ILI9341_DispString_EN(VALUE_X, VALUE_HUMI_Y, hbuf);

    LCD_SetColors(WHITE, BLACK);
    Display_FormatSteps(sbuf, steps);
    ILI9341_DispString_EN(VALUE_X, VALUE_STEP_Y, sbuf);
}

void Display_DrawWiFiButton(uint8_t wifi_status)
{
    uint16_t bg = 0x001FU;
    uint16_t fg = WHITE;

    if (wifi_status == WIFI_STATUS_CONNECTED)
    {
        bg = GREEN;
        fg = BLACK;
    }
    else if (wifi_status == WIFI_STATUS_CONNECTING)
    {
        bg = YELLOW;
        fg = BLACK;
    }
    else if ((wifi_status == WIFI_STATUS_FAILED) ||
             (wifi_status == WIFI_STATUS_NO_ESP))
    {
        bg = 0x4208U;
    }

    LCD_SetColors(bg, bg);
    ILI9341_DrawRectangle(DISPLAY_WIFI_BTN_X, DISPLAY_WIFI_BTN_Y,
                          DISPLAY_WIFI_BTN_W, DISPLAY_WIFI_BTN_H, 1U);

    LCD_SetColors(WHITE, bg);
    ILI9341_DrawRectangle(DISPLAY_WIFI_BTN_X, DISPLAY_WIFI_BTN_Y,
                          DISPLAY_WIFI_BTN_W, DISPLAY_WIFI_BTN_H, 0U);

    LCD_SetColors(fg, bg);
    ILI9341_DispString_EN((uint16_t)(DISPLAY_WIFI_BTN_X + 23U),
                          (uint16_t)(DISPLAY_WIFI_BTN_Y + 7U), "WiFi");
}

void Display_DrawUIButton(void)
{
    LCD_SetColors(0x001FU, 0x001FU);
    ILI9341_DrawRectangle(DISPLAY_UI_BTN_X, DISPLAY_UI_BTN_Y,
                          DISPLAY_UI_BTN_W, DISPLAY_UI_BTN_H, 1U);

    LCD_SetColors(WHITE, 0x001FU);
    ILI9341_DrawRectangle(DISPLAY_UI_BTN_X, DISPLAY_UI_BTN_Y,
                          DISPLAY_UI_BTN_W, DISPLAY_UI_BTN_H, 0U);

    LCD_SetColors(WHITE, 0x001FU);
    ILI9341_DispString_EN((uint16_t)(DISPLAY_UI_BTN_X + 30U),
                          (uint16_t)(DISPLAY_UI_BTN_Y + 6U), "UI");
}

void Display_DrawCustomBar(uint8_t wifi_status)
{
    uint16_t wifi_bg = 0x001FU;
    uint16_t wifi_fg = WHITE;

    if (wifi_status == WIFI_STATUS_CONNECTED)
    {
        wifi_bg = GREEN;
        wifi_fg = BLACK;
    }
    else if (wifi_status == WIFI_STATUS_CONNECTING)
    {
        wifi_bg = YELLOW;
        wifi_fg = BLACK;
    }
    else if ((wifi_status == WIFI_STATUS_FAILED) ||
             (wifi_status == WIFI_STATUS_NO_ESP))
    {
        wifi_bg = 0x4208U;
    }

    LCD_SetColors(BLACK, BLACK);
    ILI9341_Clear(0U, 240U, 240U, 80U);

    LCD_SetColors(0x4208U, 0x4208U);
    ILI9341_DrawRectangle(10U, 260U, 105U, 45U, 1U);
    LCD_SetColors(WHITE, 0x4208U);
    ILI9341_DispString_EN(41U, 274U, "LOCAL");

    LCD_SetColors(wifi_bg, wifi_bg);
    ILI9341_DrawRectangle(125U, 260U, 105U, 45U, 1U);
    LCD_SetColors(wifi_fg, wifi_bg);
    ILI9341_DispString_EN(161U, 274U, "WiFi");
}

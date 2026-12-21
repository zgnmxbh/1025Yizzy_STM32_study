#include "wifi_ui.h"

#include "bsp_ili9341_lcd.h"
#include "fonts.h"
#include "esp8266.h"
#include <string.h>

#define WIFI_UI_SSID_MAX        32U
#define WIFI_UI_PASS_MAX        64U
#define WIFI_UI_VISIBLE_CHARS   28U

#define WIFI_UI_KEY_X0          8U
#define WIFI_UI_KEY_Y0          132U
#define WIFI_UI_KEY_W           32U
#define WIFI_UI_KEY_H           28U
#define WIFI_UI_KEY_COLS        7U
#define WIFI_UI_KEY_ROWS        4U

#define WIFI_UI_FUNC_Y          252U
#define WIFI_UI_FUNC_H          30U
#define WIFI_UI_MODE_X          8U
#define WIFI_UI_MODE_W          44U
#define WIFI_UI_DEL_X           54U
#define WIFI_UI_DEL_W           40U
#define WIFI_UI_CONNECT_X       96U
#define WIFI_UI_CONNECT_W       76U
#define WIFI_UI_BACK_X          174U
#define WIFI_UI_BACK_W          58U

#define WIFI_UI_SSID_BOX_Y      60U
#define WIFI_UI_SSID_TEXT_Y     64U
#define WIFI_UI_PASS_BOX_Y      102U
#define WIFI_UI_PASS_TEXT_Y     106U
#define WIFI_UI_BOX_H           22U

static const char s_key_lower[] = "abcdefghijklmnopqrstuvwxyz.-";
static const char s_key_upper[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ_@";
static const char s_key_num[] = "0123456789!@#$%^&*()-_=+[]:;";

static char s_ssid[WIFI_UI_SSID_MAX + 1U];
static char s_password[WIFI_UI_PASS_MAX + 1U];
static uint8_t s_ssid_len = 0U;
static uint8_t s_password_len = 0U;
static uint8_t s_field = 0U;          /* 0=SSID, 1=password */
static uint8_t s_key_page = 0U;       /* 0=abc, 1=ABC, 2=123 */

static const char *WiFiUI_GetKeyPage(void)
{
    if (s_key_page == 1U)
    {
        return s_key_upper;
    }

    if (s_key_page == 2U)
    {
        return s_key_num;
    }

    return s_key_lower;
}

static const char *WiFiUI_StatusText(uint8_t status)
{
    switch (status)
    {
    case WIFI_STATUS_READY:
        return "Status: READY";
    case WIFI_STATUS_CONNECTING:
        return "Status: CONNECTING";
    case WIFI_STATUS_CONNECTED:
        return "Status: CONNECTED";
    case WIFI_STATUS_FAILED:
        return "Status: FAILED";
    case WIFI_STATUS_NO_ESP:
        return "Status: NO ESP";
    default:
        return "Status: INIT";
    }
}

static uint16_t WiFiUI_StatusColor(uint8_t status)
{
    if (status == WIFI_STATUS_CONNECTED)
    {
        return GREEN;
    }

    if ((status == WIFI_STATUS_FAILED) || (status == WIFI_STATUS_NO_ESP))
    {
        return RED;
    }

    if (status == WIFI_STATUS_CONNECTING)
    {
        return YELLOW;
    }

    return WHITE;
}

static void WiFiUI_DrawButton(uint16_t x, uint16_t w, const char *text)
{
    uint16_t text_w = (uint16_t)(strlen(text) * 8U);
    uint16_t tx = (uint16_t)(x + ((w - text_w) / 2U));
    uint16_t ty = (uint16_t)(WIFI_UI_FUNC_Y + 7U);

    LCD_SetColors(0x2945U, 0x2945U);
    ILI9341_DrawRectangle(x, WIFI_UI_FUNC_Y, w, WIFI_UI_FUNC_H, 1U);

    LCD_SetColors(WHITE, 0x2945U);
    ILI9341_DrawRectangle(x, WIFI_UI_FUNC_Y, w, WIFI_UI_FUNC_H, 0U);
    ILI9341_DispString_EN(tx, ty, (char *)text);
}

static void WiFiUI_DrawField(uint16_t box_y, uint16_t text_y,
                             const char *label, const char *value,
                             uint8_t is_password, uint8_t selected)
{
    char shown[WIFI_UI_VISIBLE_CHARS + 1U];
    uint16_t len = (uint16_t)strlen(value);
    uint16_t start;
    uint8_t i;
    uint16_t bg = (selected != 0U) ? 0x001FU : BLACK;

    LCD_SetColors(WHITE, BLACK);
    ILI9341_DispString_EN(8U, (uint16_t)(box_y - 16U), (char *)label);

    LCD_SetColors(WHITE, bg);
    ILI9341_DrawRectangle(4U, box_y, 232U, WIFI_UI_BOX_H, 1U);

    LCD_SetColors((selected != 0U) ? YELLOW : WHITE, bg);
    ILI9341_DrawRectangle(4U, box_y, 232U, WIFI_UI_BOX_H, 0U);

    if (len > WIFI_UI_VISIBLE_CHARS)
    {
        start = (uint16_t)(len - WIFI_UI_VISIBLE_CHARS);
    }
    else
    {
        start = 0U;
    }

    for (i = 0U; i < WIFI_UI_VISIBLE_CHARS; i++)
    {
        if ((uint16_t)(start + i) < len)
        {
            shown[i] = (is_password != 0U) ? '*' : value[start + i];
        }
        else
        {
            shown[i] = ' ';
        }
    }
    shown[WIFI_UI_VISIBLE_CHARS] = '\0';

    LCD_SetColors(WHITE, bg);
    ILI9341_DispString_EN(8U, text_y, shown);
}

void WiFiUI_Init(void)
{
    s_ssid[0] = '\0';
    s_password[0] = '\0';
    s_ssid_len = 0U;
    s_password_len = 0U;
    s_field = 0U;
    s_key_page = 0U;
}

void WiFiUI_Draw(uint8_t wifi_status)
{
    uint8_t row;
    uint8_t col;
    uint16_t x;
    const char *page;
    char one[2];
    char mode_text[4];

    LCD_SetColors(WHITE, BLACK);
    ILI9341_Clear(0U, 0U, LCD_X_LENGTH, LCD_Y_LENGTH);
    LCD_SetFont(&Font8x16);

    LCD_SetColors(WHITE, BLACK);
    ILI9341_DispString_EN(8U, 6U, "WiFi Setup");

    LCD_SetColors(WiFiUI_StatusColor(wifi_status), BLACK);
    ILI9341_DispString_EN(8U, 26U, (char *)WiFiUI_StatusText(wifi_status));

    WiFiUI_DrawField(WIFI_UI_SSID_BOX_Y, WIFI_UI_SSID_TEXT_Y,
                     "SSID", s_ssid, 0U, (s_field == 0U) ? 1U : 0U);
    WiFiUI_DrawField(WIFI_UI_PASS_BOX_Y, WIFI_UI_PASS_TEXT_Y,
                     "PASS", s_password, 1U, (s_field == 1U) ? 1U : 0U);

    page = WiFiUI_GetKeyPage();

    for (row = 0U; row < WIFI_UI_KEY_ROWS; row++)
    {
        for (col = 0U; col < WIFI_UI_KEY_COLS; col++)
        {
            x = (uint16_t)(WIFI_UI_KEY_X0 + col * WIFI_UI_KEY_W);
            LCD_SetColors(0x2945U, 0x2945U);
            ILI9341_DrawRectangle(x, (uint16_t)(WIFI_UI_KEY_Y0 + row * WIFI_UI_KEY_H),
                                  WIFI_UI_KEY_W - 2U, WIFI_UI_KEY_H - 2U, 1U);

            one[0] = page[row * WIFI_UI_KEY_COLS + col];
            one[1] = '\0';
            LCD_SetColors(WHITE, 0x2945U);
            ILI9341_DispString_EN((uint16_t)(x + 12U),
                                  (uint16_t)(WIFI_UI_KEY_Y0 + row * WIFI_UI_KEY_H + 6U),
                                  one);
        }
    }

    if (s_key_page == 0U)
    {
        mode_text[0] = 'a'; mode_text[1] = 'b'; mode_text[2] = 'c'; mode_text[3] = '\0';
    }
    else if (s_key_page == 1U)
    {
        mode_text[0] = 'A'; mode_text[1] = 'B'; mode_text[2] = 'C'; mode_text[3] = '\0';
    }
    else
    {
        mode_text[0] = '1'; mode_text[1] = '2'; mode_text[2] = '3'; mode_text[3] = '\0';
    }

    WiFiUI_DrawButton(WIFI_UI_MODE_X, WIFI_UI_MODE_W, mode_text);
    WiFiUI_DrawButton(WIFI_UI_DEL_X, WIFI_UI_DEL_W, "DEL");
    WiFiUI_DrawButton(WIFI_UI_CONNECT_X, WIFI_UI_CONNECT_W, "CONNECT");
    WiFiUI_DrawButton(WIFI_UI_BACK_X, WIFI_UI_BACK_W, "BACK");
}

static void WiFiUI_Append(char ch)
{
    char *buf;
    uint8_t *len;
    uint8_t max;

    if (s_field == 0U)
    {
        buf = s_ssid;
        len = &s_ssid_len;
        max = WIFI_UI_SSID_MAX;
    }
    else
    {
        buf = s_password;
        len = &s_password_len;
        max = WIFI_UI_PASS_MAX;
    }

    if (*len < max)
    {
        buf[*len] = ch;
        (*len)++;
        buf[*len] = '\0';
    }
}

static void WiFiUI_Backspace(void)
{
    if ((s_field == 0U) && (s_ssid_len > 0U))
    {
        s_ssid_len--;
        s_ssid[s_ssid_len] = '\0';
    }
    else if ((s_field == 1U) && (s_password_len > 0U))
    {
        s_password_len--;
        s_password[s_password_len] = '\0';
    }
}

WiFiUI_Event WiFiUI_HandleTouch(uint16_t x, uint16_t y)
{
    uint8_t row;
    uint8_t col;
    uint8_t index;
    const char *page;

    if ((y >= WIFI_UI_SSID_BOX_Y) && (y < (WIFI_UI_SSID_BOX_Y + WIFI_UI_BOX_H)))
    {
        s_field = 0U;
        return WIFI_UI_EVENT_REDRAW;
    }

    if ((y >= WIFI_UI_PASS_BOX_Y) && (y < (WIFI_UI_PASS_BOX_Y + WIFI_UI_BOX_H)))
    {
        s_field = 1U;
        return WIFI_UI_EVENT_REDRAW;
    }

    if ((x >= WIFI_UI_KEY_X0) &&
        (x < (WIFI_UI_KEY_X0 + WIFI_UI_KEY_COLS * WIFI_UI_KEY_W)) &&
        (y >= WIFI_UI_KEY_Y0) &&
        (y < (WIFI_UI_KEY_Y0 + WIFI_UI_KEY_ROWS * WIFI_UI_KEY_H)))
    {
        row = (uint8_t)((y - WIFI_UI_KEY_Y0) / WIFI_UI_KEY_H);
        col = (uint8_t)((x - WIFI_UI_KEY_X0) / WIFI_UI_KEY_W);
        index = (uint8_t)(row * WIFI_UI_KEY_COLS + col);

        page = WiFiUI_GetKeyPage();
        WiFiUI_Append(page[index]);
        return WIFI_UI_EVENT_REDRAW;
    }

    if ((y >= WIFI_UI_FUNC_Y) && (y < (WIFI_UI_FUNC_Y + WIFI_UI_FUNC_H)))
    {
        if ((x >= WIFI_UI_MODE_X) && (x < (WIFI_UI_MODE_X + WIFI_UI_MODE_W)))
        {
            s_key_page++;
            if (s_key_page >= 3U)
            {
                s_key_page = 0U;
            }
            return WIFI_UI_EVENT_REDRAW;
        }

        if ((x >= WIFI_UI_DEL_X) && (x < (WIFI_UI_DEL_X + WIFI_UI_DEL_W)))
        {
            WiFiUI_Backspace();
            return WIFI_UI_EVENT_REDRAW;
        }

        if ((x >= WIFI_UI_CONNECT_X) && (x < (WIFI_UI_CONNECT_X + WIFI_UI_CONNECT_W)))
        {
            if (s_ssid_len == 0U)
            {
                return WIFI_UI_EVENT_REDRAW;
            }
            return WIFI_UI_EVENT_CONNECT;
        }

        if ((x >= WIFI_UI_BACK_X) && (x < (WIFI_UI_BACK_X + WIFI_UI_BACK_W)))
        {
            return WIFI_UI_EVENT_BACK;
        }
    }

    return WIFI_UI_EVENT_NONE;
}

const char *WiFiUI_GetSSID(void)
{
    return s_ssid;
}

const char *WiFiUI_GetPassword(void)
{
    return s_password;
}

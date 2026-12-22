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
#define WIFI_UI_FUNC_H          48U
#define WIFI_UI_SHIFT_X         2U
#define WIFI_UI_SHIFT_W         40U
#define WIFI_UI_NUM_X           46U
#define WIFI_UI_NUM_W           36U
#define WIFI_UI_DEL_X           86U
#define WIFI_UI_DEL_W           36U
#define WIFI_UI_CONNECT_X       126U
#define WIFI_UI_CONNECT_W       72U
#define WIFI_UI_BACK_X          202U
#define WIFI_UI_BACK_W          36U
#define WIFI_UI_KEY_SLOP_X      4U
#define WIFI_UI_KEY_SLOP_Y      3U

#define WIFI_UI_SSID_BOX_Y      60U
#define WIFI_UI_SSID_TEXT_Y     64U
#define WIFI_UI_PASS_BOX_Y      102U
#define WIFI_UI_PASS_TEXT_Y     106U
#define WIFI_UI_BOX_H           22U

#define WIFI_UI_TOP_BTN_X       152U
#define WIFI_UI_TOP_BTN_Y       2U
#define WIFI_UI_TOP_BTN_W       80U
#define WIFI_UI_TOP_BTN_H       22U
#define WIFI_UI_SCAN_Y0         48U
#define WIFI_UI_SCAN_ROW_H      28U
#define WIFI_UI_SCAN_ROWS       7U
#define WIFI_UI_SCAN_BACK_X     8U
#define WIFI_UI_SCAN_BACK_W     70U
#define WIFI_UI_SCAN_UP_X       86U
#define WIFI_UI_SCAN_UP_W       70U
#define WIFI_UI_SCAN_DOWN_X     164U
#define WIFI_UI_SCAN_DOWN_W     68U

static const char s_key_lower[] = "abcdefghijklmnopqrstuvwxyz.-";
static const char s_key_upper[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ_@";
static const char s_key_num[] = "0123456789!@#$%^&*()-_=+[]:;";

static char s_ssid[WIFI_UI_SSID_MAX + 1U];
static char s_password[WIFI_UI_PASS_MAX + 1U];
static uint8_t s_ssid_len = 0U;
static uint8_t s_password_len = 0U;
static uint8_t s_field = 0U;          /* 0=SSID, 1=password */
static uint8_t s_key_numeric = 0U;    /* 0=字母, 1=数字/符号 */
static uint8_t s_key_uppercase = 0U;  /* 0=小写, 1=大写 */
static uint8_t s_scan_mode = 0U;      /* 0=键盘/输入，1=WiFi 列表 */
static volatile uint8_t s_scan_state = 0U; /* 0=idle, 1=scanning, 2=done, 3=failed */
static uint8_t s_scan_offset = 0U;
static volatile uint8_t s_scan_count = 0U;
static WiFiScanResult s_scan_results[ESP8266_SCAN_MAX];
static volatile uint8_t s_scan_changed = 0U;

static const char *WiFiUI_GetKeyPage(void)
{
    if (s_key_numeric != 0U)
    {
        return s_key_num;
    }

    if (s_key_uppercase != 0U)
    {
        return s_key_upper;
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

static void WiFiUI_DrawButtonState(uint16_t x, uint16_t w, const char *text, uint8_t active)
{
    uint16_t text_w = (uint16_t)(strlen(text) * 8U);
    uint16_t tx = (uint16_t)(x + ((w - text_w) / 2U));
    uint16_t ty = (uint16_t)(WIFI_UI_FUNC_Y + ((WIFI_UI_FUNC_H - 16U) / 2U));
    uint16_t bg = (active != 0U) ? 0x07E0U : 0x2945U;
    uint16_t fg = (active != 0U) ? BLACK : WHITE;

    LCD_SetColors(bg, bg);
    ILI9341_DrawRectangle(x, WIFI_UI_FUNC_Y, w, WIFI_UI_FUNC_H, 1U);

    LCD_SetColors(WHITE, bg);
    ILI9341_DrawRectangle(x, WIFI_UI_FUNC_Y, w, WIFI_UI_FUNC_H, 0U);
    LCD_SetColors(fg, bg);
    ILI9341_DispString_EN(tx, ty, (char *)text);
}

static void WiFiUI_DrawButton(uint16_t x, uint16_t w, const char *text)
{
    WiFiUI_DrawButtonState(x, w, text, 0U);
}

static void WiFiUI_DrawTopButton(const char *text)
{
    uint16_t text_w = (uint16_t)(strlen(text) * 8U);
    uint16_t tx = (uint16_t)(WIFI_UI_TOP_BTN_X + ((WIFI_UI_TOP_BTN_W - text_w) / 2U));

    LCD_SetColors(0x001FU, 0x001FU);
    ILI9341_DrawRectangle(WIFI_UI_TOP_BTN_X, WIFI_UI_TOP_BTN_Y,
                          WIFI_UI_TOP_BTN_W, WIFI_UI_TOP_BTN_H, 1U);
    LCD_SetColors(WHITE, 0x001FU);
    ILI9341_DrawRectangle(WIFI_UI_TOP_BTN_X, WIFI_UI_TOP_BTN_Y,
                          WIFI_UI_TOP_BTN_W, WIFI_UI_TOP_BTN_H, 0U);
    ILI9341_DispString_EN(tx, (uint16_t)(WIFI_UI_TOP_BTN_Y + 3U), (char *)text);
}

static void WiFiUI_DrawScanPage(void)
{
    uint8_t i;
    uint8_t j;
    uint8_t idx;
    uint8_t n;
    uint8_t v;
    char text[40];
    char signal[8];
    const char *p;
    const WiFiScanResult *r;
    unsigned char c;

    if (s_scan_state == 1U)
    {
        LCD_SetColors(WHITE, BLACK);
        ILI9341_DispString_EN(8U, 76U, "Scanning...");
        ILI9341_DispString_EN(8U, 100U, "Please wait");
        return;
    }

    if (s_scan_state == 3U)
    {
        LCD_SetColors(RED, BLACK);
        ILI9341_DispString_EN(8U, 76U, "Scan failed");
        LCD_SetColors(WHITE, BLACK);
        ILI9341_DispString_EN(8U, 100U, "Tap RESCAN to retry");
        return;
    }

    if (s_scan_count == 0U)
    {
        LCD_SetColors(WHITE, BLACK);
        ILI9341_DispString_EN(8U, 76U, "No WiFi found");
        ILI9341_DispString_EN(8U, 100U, "Tap RESCAN to retry");
        return;
    }

    for (i = 0U; i < WIFI_UI_SCAN_ROWS; i++)
    {
        idx = (uint8_t)(s_scan_offset + i);
        if (idx >= s_scan_count)
        {
            break;
        }
        r = &s_scan_results[idx];
        n = 0U;
        if ((uint8_t)(idx + 1U) >= 10U)
        {
            text[n++] = (char)('0' + ((idx + 1U) / 10U));
            text[n++] = (char)('0' + ((idx + 1U) % 10U));
        }
        else
        {
            text[n++] = ' ';
            text[n++] = (char)('0' + (idx + 1U));
        }
        text[n++] = '.';
        text[n++] = ' ';

        p = r->ssid;
        j = 0U;
        while ((*p != '\0') && (j < 16U))
        {
            c = (unsigned char)*p++;
            text[n++] = (((c >= 32U) && (c <= 126U)) ? (char)c : '?');
            j++;
        }
        text[n] = '\0';

        LCD_SetColors(WHITE, BLACK);
        ILI9341_DispString_EN(8U, (uint16_t)(WIFI_UI_SCAN_Y0 + i * WIFI_UI_SCAN_ROW_H), text);

        n = 0U;
        if (r->rssi < 0)
        {
            signal[n++] = '-';
            v = (uint8_t)(-r->rssi);
        }
        else
        {
            v = (uint8_t)r->rssi;
        }
        if (v >= 100U)
        {
            signal[n++] = (char)('0' + (v / 100U));
            v = (uint8_t)(v % 100U);
        }
        if ((v >= 10U) || (n >= 2U))
        {
            signal[n++] = (char)('0' + (v / 10U));
        }
        signal[n++] = (char)('0' + (v % 10U));
        if (r->secure != 0U)
        {
            signal[n++] = '*';
        }
        signal[n] = '\0';

        LCD_SetColors(WHITE, BLACK);
        ILI9341_DispString_EN(200U, (uint16_t)(WIFI_UI_SCAN_Y0 + i * WIFI_UI_SCAN_ROW_H), signal);
    }
}

static void WiFiUI_DrawField(uint16_t box_y, uint16_t text_y,
                             const char *label, const char *value,
                             uint8_t selected)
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
            unsigned char c = (unsigned char)value[start + i];
            shown[i] = (((c >= 32U) && (c <= 126U)) ? (char)c : '?');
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
    s_key_numeric = 0U;
    s_key_uppercase = 0U;
    s_scan_mode = 0U;
    s_scan_state = 0U;
    s_scan_offset = 0U;
    s_scan_count = 0U;
    s_scan_changed = 0U;
}

void WiFiUI_Draw(uint8_t wifi_status)
{
    uint8_t row;
    uint8_t col;
    uint16_t x;
    const char *page;
    char one[2];

    LCD_SetColors(WHITE, BLACK);
    ILI9341_Clear(0U, 0U, LCD_X_LENGTH, LCD_Y_LENGTH);
    LCD_SetFont(&Font8x16);

    LCD_SetColors(WHITE, BLACK);
    ILI9341_DispString_EN(8U, 6U, (s_scan_mode != 0U) ? "Select WiFi" : "WiFi Setup");

    LCD_SetColors(WiFiUI_StatusColor(wifi_status), BLACK);
    ILI9341_DispString_EN(8U, 26U, (char *)WiFiUI_StatusText(wifi_status));

    if (s_scan_mode != 0U)
    {
        WiFiUI_DrawTopButton((s_scan_state == 1U) ? "SCANNING" : "RESCAN");
        WiFiUI_DrawScanPage();
        WiFiUI_DrawButton(WIFI_UI_SCAN_BACK_X, WIFI_UI_SCAN_BACK_W, "BACK");
        WiFiUI_DrawButton(WIFI_UI_SCAN_UP_X, WIFI_UI_SCAN_UP_W, "UP");
        WiFiUI_DrawButton(WIFI_UI_SCAN_DOWN_X, WIFI_UI_SCAN_DOWN_W, "DOWN");
        return;
    }

    WiFiUI_DrawTopButton("SCAN");

    WiFiUI_DrawField(WIFI_UI_SSID_BOX_Y, WIFI_UI_SSID_TEXT_Y,
                     "SSID", s_ssid, (s_field == 0U) ? 1U : 0U);
    WiFiUI_DrawField(WIFI_UI_PASS_BOX_Y, WIFI_UI_PASS_TEXT_Y,
                     "PASS", s_password, (s_field == 1U) ? 1U : 0U);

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

    WiFiUI_DrawButtonState(WIFI_UI_SHIFT_X, WIFI_UI_SHIFT_W, "Aa",
                           ((s_key_numeric == 0U) && (s_key_uppercase != 0U)) ? 1U : 0U);
    WiFiUI_DrawButtonState(WIFI_UI_NUM_X, WIFI_UI_NUM_W,
                           (s_key_numeric != 0U) ? "abc" : "123",
                           s_key_numeric);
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

static void WiFiUI_SelectScan(uint8_t index)
{
    if (index >= s_scan_count)
    {
        return;
    }

    strncpy(s_ssid, s_scan_results[index].ssid, WIFI_UI_SSID_MAX);
    s_ssid[WIFI_UI_SSID_MAX] = '\0';
    s_ssid_len = (uint8_t)strlen(s_ssid);

    /* 新网络必须重新输入密码，避免把旧网络的密码带过去。 */
    s_password[0] = '\0';
    s_password_len = 0U;
    s_field = 1U;
    s_scan_mode = 0U;
}

static uint8_t WiFiUI_TouchInTopButton(uint16_t x, uint16_t y)
{
    return ((x + 4U >= WIFI_UI_TOP_BTN_X) &&
            (x < (WIFI_UI_TOP_BTN_X + WIFI_UI_TOP_BTN_W + 4U)) &&
            (y >= WIFI_UI_TOP_BTN_Y) &&
            (y < (WIFI_UI_TOP_BTN_Y + WIFI_UI_TOP_BTN_H + 5U))) ? 1U : 0U;
}

static uint8_t WiFiUI_TouchInFuncRow(uint16_t y)
{
    return ((y + 4U >= WIFI_UI_FUNC_Y) &&
            (y < (WIFI_UI_FUNC_Y + WIFI_UI_FUNC_H + 4U))) ? 1U : 0U;
}

static uint8_t WiFiUI_KeyAt(uint16_t x, uint16_t y, uint8_t *index)
{
    uint8_t row;
    uint8_t col;

    if (((x + WIFI_UI_KEY_SLOP_X) < WIFI_UI_KEY_X0) ||
        (x > (WIFI_UI_KEY_X0 + WIFI_UI_KEY_COLS * WIFI_UI_KEY_W + WIFI_UI_KEY_SLOP_X)) ||
        ((y + WIFI_UI_KEY_SLOP_Y) < WIFI_UI_KEY_Y0) ||
        (y > (WIFI_UI_KEY_Y0 + WIFI_UI_KEY_ROWS * WIFI_UI_KEY_H + WIFI_UI_KEY_SLOP_Y)))
    {
        return 0U;
    }

    if (x < WIFI_UI_KEY_X0) col = 0U;
    else
    {
        col = (uint8_t)((x - WIFI_UI_KEY_X0) / WIFI_UI_KEY_W);
        if (col >= WIFI_UI_KEY_COLS) col = (uint8_t)(WIFI_UI_KEY_COLS - 1U);
    }

    if (y < WIFI_UI_KEY_Y0) row = 0U;
    else
    {
        row = (uint8_t)((y - WIFI_UI_KEY_Y0) / WIFI_UI_KEY_H);
        if (row >= WIFI_UI_KEY_ROWS) row = (uint8_t)(WIFI_UI_KEY_ROWS - 1U);
    }

    *index = (uint8_t)(row * WIFI_UI_KEY_COLS + col);
    return 1U;
}

static uint8_t WiFiUI_KeypadFuncAt(uint16_t x)
{
    if (x < 44U) return 0U;      /* Aa */
    if (x < 84U) return 1U;      /* 123 / abc */
    if (x < 124U) return 2U;     /* DEL */
    if (x < 200U) return 3U;     /* CONNECT */
    return 4U;                   /* BACK */
}

WiFiUI_Event WiFiUI_HandleTouch(uint16_t x, uint16_t y)
{
    uint8_t index;
    const char *page;

    if (s_scan_mode != 0U)
    {
        if (WiFiUI_TouchInTopButton(x, y) != 0U)
        {
            if (s_scan_state != 1U)
            {
                s_scan_state = 1U;
                s_scan_offset = 0U;
                s_scan_changed = 0U;
                return WIFI_UI_EVENT_SCAN;
            }
            return WIFI_UI_EVENT_NONE;
        }

        if ((y >= WIFI_UI_SCAN_Y0) &&
            (y < (WIFI_UI_SCAN_Y0 + WIFI_UI_SCAN_ROWS * WIFI_UI_SCAN_ROW_H)))
        {
            index = (uint8_t)(s_scan_offset + ((y - WIFI_UI_SCAN_Y0) / WIFI_UI_SCAN_ROW_H));
            if (index < s_scan_count)
            {
                WiFiUI_SelectScan(index);
                return WIFI_UI_EVENT_REDRAW;
            }
            return WIFI_UI_EVENT_NONE;
        }

        if (WiFiUI_TouchInFuncRow(y) != 0U)
        {
            if (x < 80U)
            {
                s_scan_mode = 0U;
                return WIFI_UI_EVENT_REDRAW;
            }
            if (x < 160U)
            {
                if (s_scan_offset >= WIFI_UI_SCAN_ROWS)
                {
                    s_scan_offset = (uint8_t)(s_scan_offset - WIFI_UI_SCAN_ROWS);
                }
                else
                {
                    s_scan_offset = 0U;
                }
                return WIFI_UI_EVENT_REDRAW;
            }
            else
            {
                if ((uint8_t)(s_scan_offset + WIFI_UI_SCAN_ROWS) < s_scan_count)
                {
                    s_scan_offset = (uint8_t)(s_scan_offset + WIFI_UI_SCAN_ROWS);
                }
                return WIFI_UI_EVENT_REDRAW;
            }
        }
        return WIFI_UI_EVENT_NONE;
    }

    if (WiFiUI_TouchInTopButton(x, y) != 0U)
    {
        s_scan_mode = 1U;
        s_scan_state = 1U;
        s_scan_offset = 0U;
        s_scan_changed = 0U;
        return WIFI_UI_EVENT_SCAN;
    }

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

    if (WiFiUI_KeyAt(x, y, &index) != 0U)
    {
        page = WiFiUI_GetKeyPage();
        WiFiUI_Append(page[index]);
        return WIFI_UI_EVENT_REDRAW;
    }

    if (WiFiUI_TouchInFuncRow(y) != 0U)
    {
        index = WiFiUI_KeypadFuncAt(x);
        if (index == 0U)
        {
            s_key_uppercase ^= 1U;
            s_key_numeric = 0U;       /* 大小写切换并回到字母键盘 */
            return WIFI_UI_EVENT_REDRAW;
        }

        if (index == 1U)
        {
            s_key_numeric ^= 1U;      /* 字母键盘 <-> 数字/符号键盘 */
            return WIFI_UI_EVENT_REDRAW;
        }

        if (index == 2U)
        {
            WiFiUI_Backspace();
            return WIFI_UI_EVENT_REDRAW;
        }

        if (index == 3U)
        {
            if (s_ssid_len == 0U)
            {
                return WIFI_UI_EVENT_REDRAW;
            }
            return WIFI_UI_EVENT_CONNECT;
        }

        return WIFI_UI_EVENT_BACK;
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

void WiFiUI_ScanComplete(uint8_t ok)
{
    uint8_t i;
    uint8_t n = 0U;
    const WiFiScanResult *result;

    if (ok != 0U)
    {
        n = ESP8266_GetScanCount();
        if (n > ESP8266_SCAN_MAX)
        {
            n = ESP8266_SCAN_MAX;
        }
        for (i = 0U; i < n; i++)
        {
            result = ESP8266_GetScanResult(i);
            if (result != 0)
            {
                s_scan_results[i] = *result;
            }
        }
    }

    s_scan_count = (ok != 0U) ? n : 0U;
    s_scan_state = (ok != 0U) ? 2U : 3U;
    s_scan_offset = 0U;
    s_scan_changed = 1U;
}

uint8_t WiFiUI_TakeScanChanged(void)
{
    uint8_t changed = s_scan_changed;
    s_scan_changed = 0U;
    return changed;
}

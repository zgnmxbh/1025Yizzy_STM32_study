#include "ui_bundle.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "bsp_ili9341_lcd.h"
#include "fonts.h"
#include "font_cn16.h"
#include "sha256.h"

#define JSMN_STATIC
#define JSMN_STRICT
#include "jsmn.h"

#include <string.h>

#define UI_MAX_BYTES        3072U
#define UI_MAX_TOKENS       384U
#define UI_TOP_HEIGHT       240U

static char s_ui_json[UI_MAX_BYTES + 1U];
static char s_ui_candidate[UI_MAX_BYTES + 1U];
static jsmntok_t s_tokens[UI_MAX_TOKENS];
static SemaphoreHandle_t s_ui_mutex = 0;

static volatile uint8_t s_ui_available = 0U;
static volatile uint8_t s_ui_updated = 0U;
static char s_ui_version[24];

static uint16_t ui_parse_hex_color(const char *s, uint16_t fallback)
{
    uint16_t value = 0U;
    uint8_t i;
    char c;

    if ((s == 0) || (s[0] != '#'))
    {
        return fallback;
    }

    for (i = 0U; i < 6U; i++)
    {
        c = s[1U + i];
        value <<= 4;
        if ((c >= '0') && (c <= '9'))
        {
            value |= (uint16_t)(c - '0');
        }
        else if ((c >= 'a') && (c <= 'f'))
        {
            value |= (uint16_t)(c - 'a' + 10);
        }
        else if ((c >= 'A') && (c <= 'F'))
        {
            value |= (uint16_t)(c - 'A' + 10);
        }
        else
        {
            return fallback;
        }
    }

    return (uint16_t)(((value >> 8) & 0xF800U) |
                      ((value >> 5) & 0x07E0U) |
                      ((value >> 3) & 0x001FU));
}

static int ui_tok_next(const jsmntok_t *tokens, int index)
{
    int i = index + 1;
    int n;

    if (tokens[index].type == JSMN_OBJECT)
    {
        for (n = 0; n < tokens[index].size; n++)
        {
            i = ui_tok_next(tokens, i);   /* key */
            i = ui_tok_next(tokens, i);   /* value */
        }
        return i;
    }

    if (tokens[index].type == JSMN_ARRAY)
    {
        for (n = 0; n < tokens[index].size; n++)
        {
            i = ui_tok_next(tokens, i);
        }
        return i;
    }

    return index + 1;
}

static uint8_t ui_token_eq(const char *json, const jsmntok_t *token, const char *text)
{
    size_t len = strlen(text);

    return (token->type == JSMN_STRING) &&
           ((size_t)(token->end - token->start) == len) &&
           (memcmp(json + token->start, text, len) == 0);
}

static int ui_obj_get(const char *json, const jsmntok_t *tokens, int object, const char *key)
{
    int i;
    int n;
    int value;

    if ((object < 0) || (tokens[object].type != JSMN_OBJECT))
    {
        return -1;
    }

    i = object + 1;
    for (n = 0; n < tokens[object].size; n++)
    {
        value = ui_tok_next(tokens, i);
        if (ui_token_eq(json, &tokens[i], key))
        {
            return value;
        }
        i = ui_tok_next(tokens, value);
    }

    return -1;
}

static int ui_json_number(const char *json, const jsmntok_t *token)
{
    int i;
    int sign = 1;
    int value = 0;

    if ((token->type != JSMN_PRIMITIVE) && (token->type != JSMN_STRING))
    {
        return 0;
    }

    i = token->start;
    if ((i < token->end) && (json[i] == '-'))
    {
        sign = -1;
        i++;
    }

    for (; i < token->end; i++)
    {
        if ((json[i] < '0') || (json[i] > '9'))
        {
            break;
        }
        value = value * 10 + (json[i] - '0');
    }

    return value * sign;
}

static uint16_t ui_json_uint(const char *json, const jsmntok_t *token)
{
    int n = ui_json_number(json, token);
    return (n < 0) ? 0U : (uint16_t)n;
}

static uint16_t ui_num_field(const char *json, const jsmntok_t *tokens,
                             int object, const char *key, uint16_t fallback)
{
    int index = ui_obj_get(json, tokens, object, key);

    if (index < 0)
    {
        return fallback;
    }
    return ui_json_uint(json, &tokens[index]);
}

static int ui_int_field(const char *json, const jsmntok_t *tokens,
                        int object, const char *key, int fallback)
{
    int index = ui_obj_get(json, tokens, object, key);

    if (index < 0)
    {
        return fallback;
    }
    return ui_json_number(json, &tokens[index]);
}

static uint8_t ui_hex_nibble(char c)
{
    if ((c >= '0') && (c <= '9')) return (uint8_t)(c - '0');
    if ((c >= 'a') && (c <= 'f')) return (uint8_t)(c - 'a' + 10);
    if ((c >= 'A') && (c <= 'F')) return (uint8_t)(c - 'A' + 10);
    return 0xFFU;
}

static void ui_token_copy(const char *json, const jsmntok_t *token,
                          char *out, uint16_t out_size)
{
    uint16_t n = 0U;
    uint16_t i;
    char c;

    if ((token->type != JSMN_STRING) || (out_size == 0U))
    {
        if (out_size > 0U)
        {
            out[0] = '\0';
        }
        return;
    }

    for (i = (uint16_t)token->start; i < (uint16_t)token->end; i++)
    {
        c = json[i];
        if (c == '\\')
        {
            i++;
            if (i >= (uint16_t)token->end)
            {
                break;
            }
            c = json[i];
            if (c == 'n') c = '\n';
            else if (c == 'r') c = '\r';
            else if (c == 't') c = '\t';
        }

        if (n < (out_size - 1U))
        {
            out[n++] = c;
        }
    }

    out[n] = '\0';
}

static uint16_t ui_json_str(const char *json, const jsmntok_t *tokens, int index,
                            char *out, uint16_t out_size)
{
    if ((index < 0) || (tokens[index].type != JSMN_STRING))
    {
        if (out_size > 0U)
        {
            out[0] = '\0';
        }
        return 0U;
    }

    ui_token_copy(json, &tokens[index], out, out_size);
    return (uint16_t)strlen(out);
}

static uint16_t ui_color_token(const char *json, const jsmntok_t *tokens,
                               int index, uint16_t fallback)
{
    char buf[16];

    if ((index < 0) || (ui_json_str(json, tokens, index, buf, sizeof(buf)) == 0U))
    {
        return fallback;
    }

    return ui_parse_hex_color(buf, fallback);
}

static uint16_t ui_text_width(const char *text, uint16_t font_size)
{
    const unsigned char *p = (const unsigned char *)text;
    uint16_t width = 0U;
    uint32_t cp;

    while (*p != '\0')
    {
        if (*p < 0x80U)
        {
            cp = *p++;
            if (cp >= 32U)
            {
                width = (uint16_t)(width + ((font_size + 1U) / 2U));
            }
        }
        else if ((*p & 0xE0U) == 0xC0U)
        {
            cp = ((uint32_t)(p[0] & 0x1FU) << 6) | (p[1] & 0x3FU);
            p += 2;
            width = (uint16_t)(width + font_size);
        }
        else if ((*p & 0xF0U) == 0xE0U)
        {
            cp = ((uint32_t)(p[0] & 0x0FU) << 12) |
                 ((uint32_t)(p[1] & 0x3FU) << 6) | (p[2] & 0x3FU);
            p += 3;
            width = (uint16_t)(width + font_size);
        }
        else
        {
            p++;
        }
    }

    return width;
}

static void ui_draw_text(uint16_t x, uint16_t y, const char *text,
                         uint16_t font_size, uint16_t fore, uint16_t back)
{
    const unsigned char *p = (const unsigned char *)text;
    const uint8_t *glyph;
    uint16_t glyph_w;
    uint16_t glyph_h = font_size;
    uint32_t cp;

    if (font_size == 0U)
    {
        return;
    }

    while (*p != '\0')
    {
        if (*p < 0x80U)
        {
            cp = *p++;
            if (cp < 32U)
            {
                continue;
            }
            glyph = &Font8x16.table[(cp - 32U) * 16U];
            glyph_w = (uint16_t)((font_size + 1U) / 2U);
            if ((uint32_t)x + glyph_w > 240U)
            {
                break;
            }
            if ((uint32_t)y + glyph_h <= UI_TOP_HEIGHT)
            {
                ILI9341_DrawScaledBitmap(x, y, glyph_w, glyph_h, glyph, 8U, 16U, fore, back);
            }
            x = (uint16_t)(x + glyph_w);
        }
        else
        {
            if ((*p & 0xE0U) == 0xC0U)
            {
                cp = ((uint32_t)(p[0] & 0x1FU) << 6) | (p[1] & 0x3FU);
                p += 2;
            }
            else if ((*p & 0xF0U) == 0xE0U)
            {
                cp = ((uint32_t)(p[0] & 0x0FU) << 12) |
                     ((uint32_t)(p[1] & 0x3FU) << 6) | (p[2] & 0x3FU);
                p += 3;
            }
            else
            {
                p++;
                continue;
            }

            glyph = CN_Font_GetGlyph((uint16_t)cp);
            if (glyph == 0)
            {
                continue;
            }

            glyph_w = font_size;
            if ((uint32_t)x + glyph_w > 240U)
            {
                break;
            }
            if ((uint32_t)y + glyph_h <= UI_TOP_HEIGHT)
            {
                ILI9341_DrawScaledBitmap(x, y, glyph_w, glyph_h, glyph, 16U, 16U, fore, back);
            }
            x = (uint16_t)(x + glyph_w);
        }
    }
}

static void ui_format_value(char *buf, uint32_t value, uint8_t decimals)
{
    char digits[12];
    uint8_t n = 0U;
    uint8_t i;

    if (decimals > 3U)
    {
        decimals = 3U;
    }

    if (value == 0U)
    {
        digits[n++] = '0';
    }
    else
    {
        while ((value > 0U) && (n < 11U))
        {
            digits[n++] = (char)('0' + (value % 10U));
            value /= 10U;
        }
    }

    buf[0] = '\0';

    while (n > 0U)
    {
        n--;
        buf[strlen(buf)] = digits[n];
    }

    if (decimals > 0U)
    {
        char frac[4] = "000";
        uint16_t pos = (uint16_t)strlen(buf);

        buf[pos++] = '.';
        for (i = 0U; i < decimals; i++)
        {
            buf[pos++] = frac[i];
        }
        buf[pos] = '\0';
    }
}

static void ui_draw_metric(const char *json, const jsmntok_t *tokens,
                           int element, int values, const char *value_key,
                           uint16_t default_text, uint16_t muted, uint16_t background,
                           uint8_t temp, uint8_t humi, uint8_t valid, uint32_t steps)
{
    char label[32];
    char unit[16];
    char number[24];
    uint16_t x = ui_num_field(json, tokens, element, "x", 0U);
    uint16_t y = ui_num_field(json, tokens, element, "y", 0U);
    uint16_t box_w = ui_num_field(json, tokens, element, "w", 0U);
    uint16_t font_size = ui_num_field(json, tokens, element, "font_size", 16U);
    uint16_t color = ui_color_token(json, tokens,
                                    ui_obj_get(json, tokens, element, "color"), default_text);
    uint16_t small;
    int value_meta;
    int decimals = 0;
    uint32_t value = 0U;
    uint8_t show_value = 1U;
    uint16_t value_x = x;
    uint16_t value_y;

    if (font_size == 0U)
    {
        font_size = 16U;
    }

    label[0] = '\0';
    unit[0] = '\0';

    if ((values >= 0) && (tokens[values].type == JSMN_OBJECT))
    {
        value_meta = ui_obj_get(json, tokens, values, value_key);
        if (value_meta >= 0)
        {
            label[0] = '\0';
            unit[0] = '\0';
            (void)ui_json_str(json, tokens,
                              ui_obj_get(json, tokens, value_meta, "label"),
                              label, sizeof(label));
            (void)ui_json_str(json, tokens,
                              ui_obj_get(json, tokens, value_meta, "unit"),
                              unit, sizeof(unit));
            decimals = (uint8_t)ui_int_field(json, tokens, value_meta, "decimals", 0);
        }
    }

    if (value_key[0] == 't')
    {
        value = temp;
        show_value = valid;
    }
    else if (value_key[0] == 'h')
    {
        value = humi;
        show_value = valid;
    }
    else
    {
        value = steps;
    }

    if (show_value == 0U)
    {
        strcpy(number, "--");
    }
    else
    {
        ui_format_value(number, value, decimals);
    }

    /* 规范要求数值过长时缩字号，而不是覆盖相邻元素。 */
    if (box_w > 0U)
    {
        while (font_size > 9U)
        {
            uint16_t unit_check = (uint16_t)((font_size * 36U) / 100U);
            uint16_t total;
            if (unit_check < 9U) unit_check = 9U;
            total = ui_text_width(number, font_size);
            if ((show_value != 0U) && (unit[0] != '\0'))
            {
                total = (uint16_t)(total + 2U + ui_text_width(unit, unit_check));
            }
            if (total <= box_w)
            {
                break;
            }
            font_size--;
        }
    }

    small = (uint16_t)((font_size * 34U) / 100U);
    if (small < 9U)
    {
        small = 9U;
    }

    ui_draw_text(x, y, label, small, muted, background);

    value_y = (uint16_t)(y + small + 3U);
    ui_draw_text(value_x, value_y, number, font_size, color, background);

    if ((show_value != 0U) && (unit[0] != '\0'))
    {
        uint16_t unit_size = (uint16_t)((font_size * 36U) / 100U);
        if (unit_size < 9U)
        {
            unit_size = 9U;
        }
        value_x = (uint16_t)(value_x + ui_text_width(number, font_size) + 2U);
        ui_draw_text(value_x, (uint16_t)(value_y + font_size - unit_size), unit, unit_size,
                     muted, background);
    }
}

uint8_t UIBundle_HandleNotify(const char *json, uint16_t len)
{
    jsmntok_t *tokens = s_tokens;
    jsmn_parser parser;
    int parsed;
    int version_tok;
    int sha_tok;
    int bytes_tok;
    int bundle_tok;
    char version[24];
    char sha[65];
    int expected_bytes;
    uint16_t decoded_len;
    uint16_t i;
    BYTE digest[32];

    if ((json == 0) || (len == 0U) || (s_ui_mutex == 0))
    {
        return 0U;
    }

    if (xSemaphoreTake(s_ui_mutex, portMAX_DELAY) != pdTRUE)
    {
        return 0U;
    }

    jsmn_init(&parser);
    parsed = jsmn_parse(&parser, json, len, tokens, UI_MAX_TOKENS);
    if (parsed < 0)
    {
        xSemaphoreGive(s_ui_mutex);
        return 0U;
    }

    version_tok = ui_obj_get(json, tokens, 0, "version");
    sha_tok = ui_obj_get(json, tokens, 0, "sha256");
    bytes_tok = ui_obj_get(json, tokens, 0, "bytes");
    bundle_tok = ui_obj_get(json, tokens, 0, "bundle_b64");

    if ((version_tok < 0) || (sha_tok < 0) || (bytes_tok < 0) || (bundle_tok < 0))
    {
        xSemaphoreGive(s_ui_mutex);
        return 0U;
    }

    version[0] = '\0';
    sha[0] = '\0';
    (void)ui_json_str(json, tokens, version_tok, version, sizeof(version));
    (void)ui_json_str(json, tokens, sha_tok, sha, sizeof(sha));
    expected_bytes = ui_json_number(json, &tokens[bytes_tok]);

    if ((version[0] == '\0') || (sha[0] == '\0') ||
        (expected_bytes <= 0) || (expected_bytes > (int)UI_MAX_BYTES))
    {
        xSemaphoreGive(s_ui_mutex);
        return 0U;
    }

    /* base64 解码到候选缓冲区，不改变当前已经生效的界面。 */
    {
        const char *in = json + tokens[bundle_tok].start;
        uint16_t in_len = (uint16_t)(tokens[bundle_tok].end - tokens[bundle_tok].start);
        uint8_t bits[4];
        uint8_t vals[4];
        uint8_t count = 0U;
        uint32_t acc = 0U;

        decoded_len = 0U;
        for (i = 0U; i < in_len; i++)
        {
            unsigned char c = (unsigned char)in[i];
            if (c == '=')
            {
                break;
            }
            if ((c >= 'A') && (c <= 'Z')) vals[count] = (uint8_t)(c - 'A');
            else if ((c >= 'a') && (c <= 'z')) vals[count] = (uint8_t)(c - 'a' + 26);
            else if ((c >= '0') && (c <= '9')) vals[count] = (uint8_t)(c - '0' + 52);
            else if (c == '+') vals[count] = 62U;
            else if (c == '/') vals[count] = 63U;
            else continue;

            acc = (acc << 6) | vals[count];
            count++;
            if (count == 4U)
            {
                bits[0] = (uint8_t)((acc >> 16) & 0xFFU);
                bits[1] = (uint8_t)((acc >> 8) & 0xFFU);
                bits[2] = (uint8_t)(acc & 0xFFU);
                if ((uint32_t)decoded_len + 3U > UI_MAX_BYTES)
                {
                    xSemaphoreGive(s_ui_mutex);
                    return 0U;
                }
                s_ui_candidate[decoded_len++] = (char)bits[0];
                s_ui_candidate[decoded_len++] = (char)bits[1];
                s_ui_candidate[decoded_len++] = (char)bits[2];
                count = 0U;
                acc = 0U;
            }
        }

        if (count > 0U)
        {
            /* padding: 2 or 3 base64 chars → 1 or 2 bytes */
            uint8_t bytes_to_emit = (uint8_t)(count - 1U);
            acc <<= (uint8_t)((4U - count) * 6U);
            if ((uint32_t)decoded_len + bytes_to_emit > UI_MAX_BYTES)
            {
                xSemaphoreGive(s_ui_mutex);
                return 0U;
            }
            for (i = 0U; i < bytes_to_emit; i++)
            {
                s_ui_candidate[decoded_len++] = (char)((acc >> (16U - i * 8U)) & 0xFFU);
            }
        }
    }

    if ((decoded_len != (uint16_t)expected_bytes) ||
        (decoded_len == 0U))
    {
        xSemaphoreGive(s_ui_mutex);
        return 0U;
    }
    s_ui_candidate[decoded_len] = '\0';

    {
        SHA256_CTX ctx;
        sha256_init(&ctx);
        sha256_update(&ctx, (const BYTE *)s_ui_candidate, decoded_len);
        sha256_final(&ctx, digest);
    }

    for (i = 0U; i < 32U; i++)
    {
        if ((ui_hex_nibble(sha[i * 2U]) != (uint8_t)(digest[i] >> 4)) ||
            (ui_hex_nibble(sha[i * 2U + 1U]) != (uint8_t)(digest[i] & 0x0FU)))
        {
            xSemaphoreGive(s_ui_mutex);
            return 0U;
        }
    }

    jsmn_init(&parser);
    parsed = jsmn_parse(&parser, s_ui_candidate, decoded_len, tokens, UI_MAX_TOKENS);
    if (parsed < 0)
    {
        xSemaphoreGive(s_ui_mutex);
        return 0U;
    }

    {
        char schema[24];
        char doc_version[24];

        schema[0] = '\0';
        doc_version[0] = '\0';
        (void)ui_json_str(s_ui_candidate, tokens,
                          ui_obj_get(s_ui_candidate, tokens, 0, "schema"),
                          schema, sizeof(schema));
        (void)ui_json_str(s_ui_candidate, tokens,
                          ui_obj_get(s_ui_candidate, tokens, 0, "version"),
                          doc_version, sizeof(doc_version));

        if ((strcmp(schema, "bracelet-ui/1") != 0) ||
            (strcmp(doc_version, version) != 0))
        {
            xSemaphoreGive(s_ui_mutex);
            return 0U;
        }
    }

    memcpy(s_ui_json, s_ui_candidate, decoded_len);
    s_ui_json[decoded_len] = '\0';
    strcpy(s_ui_version, version);
    s_ui_available = 1U;
    s_ui_updated = 1U;

    xSemaphoreGive(s_ui_mutex);
    return 1U;
}

void UIBundle_Init(void)
{
    s_ui_mutex = xSemaphoreCreateMutex();
    s_ui_available = 0U;
    s_ui_updated = 0U;
    s_ui_version[0] = '\0';
}

uint8_t UIBundle_HasUI(void)
{
    return s_ui_available;
}

uint8_t UIBundle_TakeUpdated(void)
{
    uint8_t updated = s_ui_updated;
    s_ui_updated = 0U;
    return updated;
}

const char *UIBundle_GetVersion(void)
{
    return s_ui_version;
}

void UIBundle_Draw(uint8_t temp, uint8_t humi, uint8_t valid, uint32_t steps)
{
    const char *json = s_ui_json;
    jsmntok_t *tokens = s_tokens;
    jsmn_parser parser;
    int parsed;
    int values;
    int elements;
    int element;
    int next;
    int i;
    char type[16];
    uint16_t background;
    uint16_t text_color;
    uint16_t muted_color;
    uint16_t accent_color;
    uint16_t color;

    if ((s_ui_mutex == 0) || (s_ui_available == 0U))
    {
        return;
    }

    if (xSemaphoreTake(s_ui_mutex, portMAX_DELAY) != pdTRUE)
    {
        return;
    }

    jsmn_init(&parser);
    parsed = jsmn_parse(&parser, json, strlen(json), tokens, UI_MAX_TOKENS);
    if (parsed < 0)
    {
        xSemaphoreGive(s_ui_mutex);
        return;
    }

    background = ui_color_token(json, tokens,
                                ui_obj_get(json, tokens, 0, "screen") >= 0 ?
                                ui_obj_get(json, tokens, ui_obj_get(json, tokens, 0, "screen"), "background") : -1,
                                0x0000U);
    {
        int theme = ui_obj_get(json, tokens, 0, "theme");
        text_color = ui_color_token(json, tokens,
                                    ui_obj_get(json, tokens, theme, "text"), 0xFFFFU);
        muted_color = ui_color_token(json, tokens,
                                     ui_obj_get(json, tokens, theme, "muted"), text_color);
        accent_color = ui_color_token(json, tokens,
                                      ui_obj_get(json, tokens, theme, "accent"), text_color);
    }

    LCD_SetColors(background, background);
    ILI9341_Clear(0U, 0U, 240U, UI_TOP_HEIGHT);

    values = ui_obj_get(json, tokens, 0, "values");
    elements = ui_obj_get(json, tokens, 0, "elements");
    if ((elements < 0) || (tokens[elements].type != JSMN_ARRAY))
    {
        xSemaphoreGive(s_ui_mutex);
        return;
    }

    element = elements + 1;
    for (i = 0; i < tokens[elements].size; i++)
    {
        next = ui_tok_next(tokens, element);
        if (tokens[element].type != JSMN_OBJECT)
        {
            element = next;
            continue;
        }

        (void)ui_json_str(json, tokens, ui_obj_get(json, tokens, element, "type"),
                          type, sizeof(type));

        if (strcmp(type, "text") == 0)
        {
            char text[128];
            uint16_t x = ui_num_field(json, tokens, element, "x", 0U);
            uint16_t y = ui_num_field(json, tokens, element, "y", 0U);
            uint16_t font_size = ui_num_field(json, tokens, element, "font_size", 12U);
            color = ui_color_token(json, tokens,
                                   ui_obj_get(json, tokens, element, "color"), text_color);
            if (font_size == 0U)
            {
                font_size = 12U;
            }
            (void)ui_json_str(json, tokens, ui_obj_get(json, tokens, element, "text"),
                              text, sizeof(text));
            ui_draw_text(x, y, text, font_size, color, background);
        }
        else if (strcmp(type, "metric") == 0)
        {
            char value_key[16];
            value_key[0] = '\0';
            (void)ui_json_str(json, tokens, ui_obj_get(json, tokens, element, "value"),
                              value_key, sizeof(value_key));
            ui_draw_metric(json, tokens, element, values, value_key,
                           text_color, muted_color, background, temp, humi, valid, steps);
        }
        else if (strcmp(type, "progress") == 0)
        {
            uint16_t x = ui_num_field(json, tokens, element, "x", 0U);
            uint16_t y = ui_num_field(json, tokens, element, "y", 0U);
            uint16_t w = ui_num_field(json, tokens, element, "w", 0U);
            uint16_t h = ui_num_field(json, tokens, element, "h", 0U);
            uint32_t max = (uint32_t)ui_int_field(json, tokens, element, "max", 0);
            uint16_t bar_color = ui_color_token(json, tokens,
                                                ui_obj_get(json, tokens, element, "color"), accent_color);
            uint16_t bar_bg = ui_color_token(json, tokens,
                                             ui_obj_get(json, tokens, element, "background"), background);
            uint32_t fill;
            if ((w == 0U) || (h == 0U) || (max == 0U))
            {
                element = next;
                continue;
            }
            if (steps >= max) fill = w;
            else fill = (uint32_t)(((uint64_t)steps * w) / max);
            LCD_SetColors(bar_bg, bar_bg);
            ILI9341_DrawRectangle(x, y, w, h, 1U);
            if (fill > 0U)
            {
                LCD_SetColors(bar_color, bar_color);
                ILI9341_DrawRectangle(x, y, (uint16_t)fill, h, 1U);
            }
        }
        else if (strcmp(type, "divider") == 0)
        {
            uint16_t x = ui_num_field(json, tokens, element, "x", 0U);
            uint16_t y = ui_num_field(json, tokens, element, "y", 0U);
            uint16_t w = ui_num_field(json, tokens, element, "w", 0U);
            uint16_t h = ui_num_field(json, tokens, element, "h", 0U);
            if (h == 0U) h = 1U;
            color = ui_color_token(json, tokens,
                                   ui_obj_get(json, tokens, element, "color"), muted_color);
            LCD_SetColors(color, color);
            ILI9341_DrawRectangle(x, y, w, h, 1U);
        }

        element = next;
    }

    xSemaphoreGive(s_ui_mutex);
}

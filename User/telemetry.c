#include "telemetry.h"

#include <string.h>

#define TELEMETRY_SLOW_MS        30000UL
#define TELEMETRY_WALK_MS         5000UL
#define TELEMETRY_WALK_HOLD_MS    5000UL
#define TELEMETRY_FAST_DT          1U
#define TELEMETRY_FAST_DH          3U

static uint8_t s_started = 0U;
static uint8_t s_last_valid = 0U;
static uint8_t s_last_temp = 0U;
static uint8_t s_last_humi = 0U;
static uint8_t s_walking = 0U;
static uint32_t s_last_steps = 0U;
static uint32_t s_uploaded_steps = 0U;
static uint32_t s_last_upload_ms = 0U;
static uint32_t s_last_motion_ms = 0U;
static uint32_t s_seq = 0U;

static uint8_t abs_diff_u8(uint8_t a, uint8_t b)
{
    return (a > b) ? (uint8_t)(a - b) : (uint8_t)(b - a);
}

static uint16_t append_text(char *out, uint16_t pos, uint16_t size, const char *text)
{
    while ((*text != '\0') && (pos + 1U < size))
    {
        out[pos++] = *text++;
    }
    return pos;
}

static uint16_t append_uint(char *out, uint16_t pos, uint16_t size, uint32_t value)
{
    char digits[12];
    uint8_t n = 0U;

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

    while ((n > 0U) && (pos + 1U < size))
    {
        n--;
        out[pos++] = digits[n];
    }
    return pos;
}

static uint16_t build_json(char *out, uint16_t size,
                           uint8_t temp, uint8_t humi, uint32_t steps)
{
    uint16_t pos = 0U;

    pos = append_text(out, pos, size, "{\"temperature\":");
    pos = append_uint(out, pos, size, temp);
    pos = append_text(out, pos, size, ",\"humidity\":");
    pos = append_uint(out, pos, size, humi);
    pos = append_text(out, pos, size, ",\"steps\":");
    pos = append_uint(out, pos, size, steps);
    pos = append_text(out, pos, size, ",\"seq\":");
    pos = append_uint(out, pos, size, ++s_seq);
    pos = append_text(out, pos, size, "}");
    out[(pos < size) ? pos : (size - 1U)] = '\0';
    return pos;
}

void Telemetry_Reset(void)
{
    s_started = 0U;
    s_last_valid = 0U;
    s_walking = 0U;
    s_last_steps = 0U;
    s_uploaded_steps = 0U;
    s_last_upload_ms = 0U;
    s_last_motion_ms = 0U;
}

uint8_t Telemetry_Step(uint32_t now_ms, uint8_t valid, uint8_t temp, uint8_t humi,
                       uint32_t steps, char *out, uint16_t out_size)
{
    uint8_t due = 0U;
    uint8_t was_walking = s_walking;

    if ((out == 0) || (out_size < 64U))
    {
        return 0U;
    }

    /* Steps are valid even while the DHT11 read failed. */
    if (steps > s_last_steps)
    {
        s_last_steps = steps;
        s_last_motion_ms = now_ms;
        s_walking = 1U;
    }
    else if (s_walking != 0U)
    {
        if ((uint32_t)(now_ms - s_last_motion_ms) >= TELEMETRY_WALK_HOLD_MS)
        {
            s_walking = 0U;
        }
    }

    if (valid == 0U)
    {
        s_last_valid = 0U;
        return 0U;
    }

    if (s_started == 0U)
    {
        due = 1U;
    }
    else if (s_last_valid == 0U)
    {
        due = 1U;
    }
    else if ((s_walking != 0U) && (was_walking == 0U))
    {
        due = 1U;       /* 静止 -> 行走：立即上报 */
    }
    else if (abs_diff_u8(temp, s_last_temp) >= TELEMETRY_FAST_DT ||
             abs_diff_u8(humi, s_last_humi) >= TELEMETRY_FAST_DH)
    {
        due = 1U;       /* 温湿度变化快：立即上报 */
    }
    else if ((s_walking != 0U) &&
             ((uint32_t)(now_ms - s_last_upload_ms) >= TELEMETRY_WALK_MS))
    {
        due = 1U;       /* 行走中实时更新：5 秒 */
    }
    else if ((uint32_t)(now_ms - s_last_upload_ms) >= TELEMETRY_SLOW_MS)
    {
        due = 1U;       /* 变化缓慢：30 秒心跳式上报 */
    }

    if (due == 0U)
    {
        if (steps != s_uploaded_steps)
        {
            /* steps changed but walking did not cross a trigger; next loop will */
        }
        return 0U;
    }

    (void)build_json(out, out_size, temp, humi, steps);
    s_started = 1U;
    s_last_valid = 1U;
    s_last_temp = temp;
    s_last_humi = humi;
    s_uploaded_steps = steps;
    s_last_upload_ms = now_ms;
    return 1U;
}

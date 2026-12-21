#include "app_tasks.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "key.h"
#include "led.h"
#include "buzzer.h"
#include "uart.h"
#include "dht11.h"
#include "display.h"
#include "touch.h"
#include "mpu6050.h"
#include "pedometer.h"

/* 两个开关状态由按键任务和串口任务修改，LED/蜂鸣器任务读取；
 * 跨任务共享，必须加 volatile 防止编译器优化缓存 */
static volatile uint8_t s_led_on = 0U;
static volatile uint8_t s_buzzer_on = 0U;

/* 触摸任务翻转语言和温度单位，显示任务读取；DHT 任务提供温湿度 */
static volatile uint8_t s_ui_language = DISPLAY_LANG_CN;
static volatile uint8_t s_ui_unit = DISPLAY_UNIT_C;
static volatile uint8_t s_dht_temp = 0U;
static volatile uint8_t s_dht_humi = 0U;
static volatile uint8_t s_dht_valid = 0U;
static volatile uint32_t s_step_count = 0U;

/* 串口发送互斥量，避免 DHT11 数据与命令回显交错 */
static SemaphoreHandle_t s_uart_mutex = 0;

static void DHT11_SendUART(uint8_t temp, uint8_t humi, uint8_t valid)
{
    if (valid == 0U)
    {
        UART_SendString("DHT11 error\r\n");
        return;
    }

    UART_SendString("Temp: ");
    UART_SendByte((uint8_t)('0' + (temp / 10U)));
    UART_SendByte((uint8_t)('0' + (temp % 10U)));
    UART_SendString(" C, Humi: ");

    UART_SendByte((uint8_t)('0' + (humi / 10U)));
    UART_SendByte((uint8_t)('0' + (humi % 10U)));
    UART_SendString(" %\r\n");
}

/* 按键任务：K1 切换 LED，K2 切换蜂鸣器 */
static void Task_Key(void *arg)
{
    uint8_t event;

    (void)arg;

    for (;;)
    {
        event = Key_Scan();

        if ((event & KEY_EVENT_K1) != 0U)
        {
            s_led_on = (s_led_on == 0U) ? 1U : 0U;
        }

        if ((event & KEY_EVENT_K2) != 0U)
        {
            s_buzzer_on = (s_buzzer_on == 0U) ? 1U : 0U;
        }

        vTaskDelay(pdMS_TO_TICKS(5U));
    }
}

/* 串口命令任务：收到 1/2/3/4 后控制 LED/蜂鸣器，并回显字符 */
static void Task_UART(void *arg)
{
    uint8_t data;

    (void)arg;

    for (;;)
    {
        /* 把环形缓冲区中的数据全部取出处理，避免回显时丢数据 */
        while (UART_ReadByte(&data) != 0U)
        {
            xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
            UART_SendByte(data);
            xSemaphoreGive(s_uart_mutex);

            switch (data)
            {
            case '1':
                s_led_on = 1U;
                break;

            case '2':
                s_led_on = 0U;
                break;

            case '3':
                s_buzzer_on = 1U;
                break;

            case '4':
                s_buzzer_on = 0U;
                break;

            default:
                break;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(1U));
    }
}

/* LED 任务：红 -> 绿 -> 蓝 -> 白，白色保持到被关闭 */
static void Task_LED(void *arg)
{
    (void)arg;

    for (;;)
    {
        if (s_led_on == 0U)
        {
            LED_Off();
            vTaskDelay(pdMS_TO_TICKS(20U));
            continue;
        }

        LED_Red();
        vTaskDelay(pdMS_TO_TICKS(500U));
        if (s_led_on == 0U)
        {
            continue;
        }

        LED_Green();
        vTaskDelay(pdMS_TO_TICKS(500U));
        if (s_led_on == 0U)
        {
            continue;
        }

        LED_Blue();
        vTaskDelay(pdMS_TO_TICKS(500U));
        if (s_led_on == 0U)
        {
            continue;
        }

        LED_White();
        while (s_led_on != 0U)
        {
            vTaskDelay(pdMS_TO_TICKS(20U));
        }

        LED_Off();
    }
}

/* 蜂鸣器任务：开启时持续响，关闭时静音 */
static void Task_Buzzer(void *arg)
{
    (void)arg;

    for (;;)
    {
        if (s_buzzer_on != 0U)
        {
            Buzzer_On();
        }
        else
        {
            Buzzer_Off();
        }

        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

/* DHT11 采集 + 串口回传任务，屏幕由 Task_Display 负责 */
static void Task_DHT(void *arg)
{
    uint8_t temp = 0U;
    uint8_t humi = 0U;
    uint8_t valid;

    (void)arg;

    vTaskDelay(pdMS_TO_TICKS(1000U));   /* 等 DHT11 上电稳定 */

    for (;;)
    {
        valid = (DHT11_Read(&temp, &humi) == 0U) ? 1U : 0U;

        s_dht_temp = temp;
        s_dht_humi = humi;
        s_dht_valid = valid;

        xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
        DHT11_SendUART(temp, humi, valid);
        xSemaphoreGive(s_uart_mutex);

        vTaskDelay(pdMS_TO_TICKS(2000U));
    }
}

static void MPU6050_SendUInt(uint32_t value)
{
    char buf[10];
    uint8_t n = 0U;

    if (value == 0U)
    {
        UART_SendByte('0');
        return;
    }

    while ((value > 0U) && (n < 10U))
    {
        buf[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    }

    while (n > 0U)
    {
        n--;
        UART_SendByte((uint8_t)buf[n]);
    }
}

/* 输出定点小数，value 为放大 10^decimals 后的整数 */
static void MPU6050_SendFixed(int32_t value, uint8_t decimals)
{
    uint32_t v;
    uint32_t scale = 1U;
    uint8_t i;

    if (value < 0)
    {
        UART_SendByte('-');
        v = (uint32_t)(-value);
    }
    else
    {
        v = (uint32_t)value;
    }

    for (i = 0U; i < decimals; i++)
    {
        scale *= 10U;
    }

    MPU6050_SendUInt(v / scale);

    if (decimals > 0U)
    {
        UART_SendByte('.');
        v %= scale;

        for (i = decimals; i > 0U; i--)
        {
            scale /= 10U;
            UART_SendByte((uint8_t)('0' + ((v / scale) % 10U)));
        }
    }
}

static void MPU6050_SendUART(const MPU6050_Data *data, uint32_t steps)
{
    UART_SendString("MPU6050 AX=");
    MPU6050_SendFixed(((int32_t)data->accel_x * 100L) / 16384L, 2U);
    UART_SendString("g AY=");
    MPU6050_SendFixed(((int32_t)data->accel_y * 100L) / 16384L, 2U);
    UART_SendString("g AZ=");
    MPU6050_SendFixed(((int32_t)data->accel_z * 100L) / 16384L, 2U);
    UART_SendString("g GX=");
    MPU6050_SendFixed(((int32_t)data->gyro_x * 100L) / 164L, 1U);
    UART_SendString("dps GY=");
    MPU6050_SendFixed(((int32_t)data->gyro_y * 100L) / 164L, 1U);
    UART_SendString("dps GZ=");
    MPU6050_SendFixed(((int32_t)data->gyro_z * 100L) / 164L, 1U);
    UART_SendString("dps T=");
    MPU6050_SendFixed(((int32_t)data->temp_raw * 100L) / 340L + 3653L, 2U);
    UART_SendString("C Steps=");
    MPU6050_SendUInt(steps);
    UART_SendString("\r\n");
}

/* MPU6050 任务：50 Hz 采样计步，每 500 ms 输出一次数据 */
static void Task_MPU6050(void *arg)
{
    MPU6050_Data data;
    Pedometer pedometer;
    uint8_t ready = 0U;
    uint32_t now_ms;
    uint32_t last_report_ms = 0U;

    (void)arg;

    Pedometer_Init(&pedometer);

    for (;;)
    {
        if (ready == 0U)
        {
            if (MPU6050_Init() != 0U)
            {
                ready = 1U;
            }
            else
            {
                xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
                UART_SendString("MPU6050 not found\r\n");
                xSemaphoreGive(s_uart_mutex);

                vTaskDelay(pdMS_TO_TICKS(2000U));
                continue;
            }
        }

        if (MPU6050_Read(&data) != 0U)
        {
            now_ms = (uint32_t)xTaskGetTickCount();
            Pedometer_Update(&pedometer, &data, now_ms);
            s_step_count = Pedometer_GetSteps(&pedometer);

            if ((uint32_t)(now_ms - last_report_ms) >= 500U)
            {
                xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
                MPU6050_SendUART(&data, s_step_count);
                xSemaphoreGive(s_uart_mutex);

                last_report_ms = now_ms;
            }
        }
        else
        {
            ready = 0U;

            xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
            UART_SendString("MPU6050 read error\r\n");
            xSemaphoreGive(s_uart_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

/* 触摸任务：中文按钮翻转中/英文，华氏按钮翻转摄氏/华氏 */
static void Task_Touch(void *arg)
{
    uint8_t raw;
    uint8_t last_raw = 0U;
    uint8_t stable = 0U;
    uint8_t last_action = 0U;

    (void)arg;

    for (;;)
    {
        raw = Touch_GetButton();

        if (raw == last_raw)
        {
            if (raw != stable)
            {
                stable = raw;
            }
        }
        else
        {
            last_raw = raw;
        }

        if ((stable != 0U) && (stable != last_action))
        {
            if (stable == 1U)
            {
                s_ui_language ^= 1U;      /* 中文 <-> English */
            }
            else if (stable == 2U)
            {
                s_ui_unit ^= 1U;          /* 摄氏度 <-> 华氏度 */
            }

            last_action = stable;
        }
        else if (stable == 0U)
        {
            last_action = 0U;
        }

        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

/* 显示任务：唯一操作 LCD 的任务，负责界面切换和数值刷新 */
static void Task_Display(void *arg)
{
    uint8_t language;
    uint8_t unit;
    uint8_t last_language = 0xFFU;
    uint8_t last_unit = 0xFFU;
    uint8_t last_temp = 0U;
    uint8_t last_humi = 0U;
    uint8_t last_valid = 0xFFU;
    uint32_t last_steps = 0xFFFFFFFFU;

    (void)arg;

    for (;;)
    {
        language = s_ui_language;
        unit = s_ui_unit;

        if ((language != last_language) || (unit != last_unit))
        {
            Display_DrawFrame(language, unit);
            Display_DrawValues(language, unit, s_dht_temp, s_dht_humi, s_dht_valid,
                               s_step_count);

            last_language = language;
            last_unit = unit;
            last_temp = s_dht_temp;
            last_humi = s_dht_humi;
            last_valid = s_dht_valid;
            last_steps = s_step_count;
        }
        else if ((s_dht_temp != last_temp) || (s_dht_humi != last_humi) ||
                 (s_dht_valid != last_valid) || (s_step_count != last_steps))
        {
            Display_DrawValues(language, unit, s_dht_temp, s_dht_humi, s_dht_valid,
                               s_step_count);

            last_temp = s_dht_temp;
            last_humi = s_dht_humi;
            last_valid = s_dht_valid;
            last_steps = s_step_count;
        }

        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

void AppTasks_Start(void)
{
    s_uart_mutex = xSemaphoreCreateMutex();
    if (s_uart_mutex == 0)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_Key, "KEY", 128U, 0, 3U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_UART, "UART", 128U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_LED, "LED", 128U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_Buzzer, "BEEP", 128U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_DHT, "DHT", 256U, 0, 4U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_MPU6050, "MPU", 256U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_Touch, "TOUCH", 128U, 0, 3U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }

    if (xTaskCreate(Task_Display, "DISPLAY", 256U, 0, 2U, 0) != pdPASS)
    {
        while (1)
        {
        }
    }
}

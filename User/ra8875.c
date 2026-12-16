#include "ra8875.h"
#include "delay.h"

/* FSMC Bank1 NOR/SRAM1，RS 接 FSMC_A16 */
#define RA8875_CMD_ADDR     (*(volatile uint16_t *)0x60000000U)
#define RA8875_DATA_ADDR    (*(volatile uint16_t *)0x60020000U)

/* RA8875 常用寄存器 */
#define RA8875_REG_PWRR     0x01U
#define RA8875_REG_MRWC     0x02U
#define RA8875_REG_PCSR     0x04U
#define RA8875_REG_SYSR     0x10U
#define RA8875_REG_HDWR     0x14U
#define RA8875_REG_HNDFTR   0x15U
#define RA8875_REG_HNDR     0x16U
#define RA8875_REG_HSTR     0x17U
#define RA8875_REG_HPWR     0x18U
#define RA8875_REG_VDHR0    0x19U
#define RA8875_REG_VDHR1    0x1AU
#define RA8875_REG_VNDR0    0x1BU
#define RA8875_REG_VNDR1    0x1CU
#define RA8875_REG_VSTR0    0x1DU
#define RA8875_REG_VSTR1    0x1EU
#define RA8875_REG_VPWR     0x1FU
#define RA8875_REG_HSAW0    0x30U
#define RA8875_REG_HSAW1    0x31U
#define RA8875_REG_VSAW0    0x32U
#define RA8875_REG_VSAW1    0x33U
#define RA8875_REG_HEAW0    0x34U
#define RA8875_REG_HEAW1    0x35U
#define RA8875_REG_VEAW0    0x36U
#define RA8875_REG_VEAW1    0x37U
#define RA8875_REG_MWCR0    0x40U
#define RA8875_REG_MCLR     0x8EU
#define RA8875_REG_PLLC1    0x88U
#define RA8875_REG_PLLC2    0x89U
#define RA8875_REG_MWCR1    0x22U

static void RA8875_WriteCmd(uint8_t cmd)
{
    RA8875_CMD_ADDR = (uint16_t)cmd;
}

static void RA8875_WriteData(uint8_t data)
{
    RA8875_DATA_ADDR = (uint16_t)data;
}

static void RA8875_WriteReg(uint8_t reg, uint8_t value)
{
    RA8875_WriteCmd(reg);
    RA8875_WriteData(value);
}

static void RA8875_GPIO_Config(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE, ENABLE);

    /* FSMC 数据线和控制线：PD0/1/4/5/7/8/9/10/11/14/15，PE7~PE15 */
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;

    gpio.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_4 | GPIO_Pin_5 |
                    GPIO_Pin_7 | GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10 |
                    GPIO_Pin_11 | GPIO_Pin_14 | GPIO_Pin_15;
    GPIO_Init(GPIOD, &gpio);

    gpio.GPIO_Pin = GPIO_Pin_7 | GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10 |
                    GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 |
                    GPIO_Pin_15;
    GPIO_Init(GPIOE, &gpio);

    /* PD12：背光，低电平点亮 */
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Pin  = GPIO_Pin_12;
    GPIO_Init(GPIOD, &gpio);
    GPIO_SetBits(GPIOD, GPIO_Pin_12);

    /* PE1：RA8875 复位，低电平复位 */
    gpio.GPIO_Pin = GPIO_Pin_1;
    GPIO_Init(GPIOE, &gpio);
    GPIO_SetBits(GPIOE, GPIO_Pin_1);
}

static void RA8875_FSMC_Config(void)
{
    FSMC_NORSRAMInitTypeDef init = {0};
    FSMC_NORSRAMTimingInitTypeDef timing = {0};

    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_FSMC, ENABLE);

    timing.FSMC_AddressSetupTime      = 0x02U;
    timing.FSMC_AddressHoldTime       = 0x00U;
    timing.FSMC_DataSetupTime         = 0x04U;
    timing.FSMC_BusTurnAroundDuration = 0x00U;
    timing.FSMC_CLKDivision           = 0x00U;
    timing.FSMC_DataLatency           = 0x00U;
    timing.FSMC_AccessMode            = FSMC_AccessMode_A;

    init.FSMC_Bank                  = FSMC_Bank1_NORSRAM1;
    init.FSMC_DataAddressMux        = FSMC_DataAddressMux_Disable;
    init.FSMC_MemoryType            = FSMC_MemoryType_NOR;
    init.FSMC_MemoryDataWidth        = FSMC_MemoryDataWidth_16b;
    init.FSMC_BurstAccessMode       = FSMC_BurstAccessMode_Disable;
    init.FSMC_WaitSignalPolarity    = FSMC_WaitSignalPolarity_Low;
    init.FSMC_WrapMode              = FSMC_WrapMode_Disable;
    init.FSMC_WaitSignalActive      = FSMC_WaitSignalActive_BeforeWaitState;
    init.FSMC_WriteOperation        = FSMC_WriteOperation_Enable;
    init.FSMC_WaitSignal            = FSMC_WaitSignal_Disable;
    init.FSMC_ExtendedMode          = FSMC_ExtendedMode_Disable;
    init.FSMC_WriteBurst            = FSMC_WriteBurst_Disable;
    init.FSMC_ReadWriteTimingStruct = &timing;
    init.FSMC_WriteTimingStruct     = &timing;

    FSMC_NORSRAMInit(&init);
    FSMC_NORSRAMCmd(FSMC_Bank1_NORSRAM1, ENABLE);
}

static void RA8875_Reset(void)
{
    GPIO_ResetBits(GPIOE, GPIO_Pin_1);
    Delay_a(20U);
    GPIO_SetBits(GPIOE, GPIO_Pin_1);
    Delay_a(50U);
}

void RA8875_SetTextColor(uint16_t fore_color, uint16_t back_color)
{
    RA8875_WriteReg(0x63U, (uint8_t)((fore_color & 0xF800U) >> 11));
    RA8875_WriteReg(0x64U, (uint8_t)((fore_color & 0x07E0U) >> 5));
    RA8875_WriteReg(0x65U, (uint8_t)(fore_color & 0x001FU));

    RA8875_WriteReg(0x60U, (uint8_t)((back_color & 0xF800U) >> 11));
    RA8875_WriteReg(0x61U, (uint8_t)((back_color & 0x07E0U) >> 5));
    RA8875_WriteReg(0x62U, (uint8_t)(back_color & 0x001FU));
}

void RA8875_SetTextSize(uint8_t scale)
{
    if (scale > 3U)
    {
        scale = 3U;
    }

    RA8875_WriteReg(RA8875_REG_MWCR1, (uint8_t)((scale << 2) | scale));
}

void RA8875_Clear(void)
{
    RA8875_WriteReg(RA8875_REG_MCLR, 0x80U);
    Delay_a(500U);
}

static void RA8875_SetCursor(uint16_t x, uint16_t y)
{
    RA8875_WriteReg(0x2AU, (uint8_t)(x & 0xFFU));
    RA8875_WriteReg(0x2BU, (uint8_t)(x >> 8));
    RA8875_WriteReg(0x2CU, (uint8_t)(y & 0xFFU));
    RA8875_WriteReg(0x2DU, (uint8_t)(y >> 8));
}

void RA8875_DispString(uint16_t x, uint16_t y, const char *str)
{
    RA8875_SetCursor(x, y);
    RA8875_WriteCmd(RA8875_REG_MRWC);

    while (*str != '\0')
    {
        RA8875_WriteData((uint8_t)*str);
        str++;
        Delay_a(1U);                    /* 等内部字体绘制完成 */
    }
}

void RA8875_Init(void)
{
    RA8875_GPIO_Config();
    RA8875_FSMC_Config();
    RA8875_Reset();

    /* 800x480 时钟配置 */
    RA8875_WriteReg(RA8875_REG_PLLC1, 0x0BU);
    Delay_a(1U);
    RA8875_WriteReg(RA8875_REG_PLLC2, 0x02U);
    Delay_a(1U);

    /* 16 位 MCU 接口，16bpp */
    RA8875_WriteReg(RA8875_REG_SYSR, 0x0FU);

    /* 像素时钟：PCLK = 系统时钟 / 2 */
    RA8875_WriteReg(RA8875_REG_PCSR, 0x81U);
    Delay_a(1U);

    /* 800x480 水平时序 */
    RA8875_WriteReg(RA8875_REG_HDWR,   99U);
    RA8875_WriteReg(RA8875_REG_HNDFTR, 0x00U);
    RA8875_WriteReg(RA8875_REG_HNDR,   3U);
    RA8875_WriteReg(RA8875_REG_HSTR,   3U);
    RA8875_WriteReg(RA8875_REG_HPWR,   11U);

    /* 800x480 垂直时序 */
    RA8875_WriteReg(RA8875_REG_VDHR0, 0xDFU);
    RA8875_WriteReg(RA8875_REG_VDHR1, 0x01U);
    RA8875_WriteReg(RA8875_REG_VNDR0, 0x1FU);
    RA8875_WriteReg(RA8875_REG_VNDR1, 0x00U);
    RA8875_WriteReg(RA8875_REG_VSTR0, 0x16U);
    RA8875_WriteReg(RA8875_REG_VSTR1, 0x00U);
    RA8875_WriteReg(RA8875_REG_VPWR,  1U);

    /* 活动窗口 */
    RA8875_WriteReg(RA8875_REG_HSAW0, 0x00U);
    RA8875_WriteReg(RA8875_REG_HSAW1, 0x00U);
    RA8875_WriteReg(RA8875_REG_VSAW0, 0x00U);
    RA8875_WriteReg(RA8875_REG_VSAW1, 0x00U);
    RA8875_WriteReg(RA8875_REG_HEAW0, 0x1FU);
    RA8875_WriteReg(RA8875_REG_HEAW1, 0x03U);
    RA8875_WriteReg(RA8875_REG_VEAW0, 0xDFU);
    RA8875_WriteReg(RA8875_REG_VEAW1, 0x01U);

    /* 文本模式，内部字体 */
    RA8875_WriteReg(RA8875_REG_MWCR0, 0x80U);
    RA8875_WriteReg(0x21U, 0x00U);

    /* 白字黑底，2 倍字体 */
    RA8875_SetTextColor(RA8875_WHITE, RA8875_BLACK);
    RA8875_SetTextSize(1U);

    /* 清屏，然后开显示和背光 */
    RA8875_Clear();
    RA8875_WriteReg(RA8875_REG_PWRR, 0x80U);
    GPIO_ResetBits(GPIOD, GPIO_Pin_12);
}

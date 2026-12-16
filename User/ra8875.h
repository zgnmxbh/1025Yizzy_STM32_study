#ifndef __RA8875_H
#define __RA8875_H

#include "stm32f10x.h"

/* 野火 5 寸屏：RA8875，800x480，16 位并口 FSMC */
#define RA8875_WIDTH        800U
#define RA8875_HEIGHT       480U

#define RA8875_BLACK        0x0000U
#define RA8875_WHITE        0xFFFFU
#define RA8875_RED          0xF800U

void RA8875_Init(void);
void RA8875_Clear(void);
void RA8875_SetTextColor(uint16_t fore_color, uint16_t back_color);
void RA8875_SetTextSize(uint8_t scale);
void RA8875_DispString(uint16_t x, uint16_t y, const char *str);

#endif /* __RA8875_H */

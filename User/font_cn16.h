#ifndef __FONT_CN16_H
#define __FONT_CN16_H

#include "stm32f10x.h"

/* 返回 16x16 汉字点阵，每行 2 字节，高位在左；未找到返回 0 */
const uint8_t *CN_Font_GetGlyph(uint16_t codepoint);

#endif /* __FONT_CN16_H */

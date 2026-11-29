#pragma once
#include <stdint.h>

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define TFT_BLACK  0x0000
#define TFT_WHITE  0xFFFF
#define TFT_RED    RGB565(255, 60, 60)
#define TFT_CYAN   RGB565(60, 220, 255)
#define TFT_YELLOW RGB565(255, 220, 0)
#define TFT_GREEN  RGB565(60, 255, 90)
#define TFT_GREY   RGB565(140, 140, 140)

#define TFT_W 320
#define TFT_H 240

void tft_init(void);
void tft_fill(uint16_t color);
void tft_fill_rect(int x, int y, int w, int h, uint16_t color);
//uppercase letters, digits and basic punctuation only; each char cell 6*scale px wide
void tft_text(int x, int y, const char *s, int scale, uint16_t fg, uint16_t bg);
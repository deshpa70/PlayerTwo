#pragma once
#include <stdint.h>

//3-bit colour: bit0 = R, bit1 = G, bit2 = B
enum { C_BLACK = 0, C_RED = 1, C_GREEN = 2, C_YELLOW = 3, C_BLUE = 4, C_MAGENTA = 5, C_CYAN = 6, C_WHITE = 7 };

#define MATRIX_W 64
#define MATRIX_H 32

void hub75_init(void);
void hub75_clear(void);
void hub75_pixel(int x, int y, uint8_t c);
void hub75_rect(int x, int y, int w, int h, uint8_t c);
void hub75_present(void);//wait for core 1 to take this frame at the next scan boundary
void hub75_core1_entry(void);//run on core 1: never returns
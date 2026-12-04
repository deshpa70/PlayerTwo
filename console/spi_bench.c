#include <stdio.h>

#include "pico/stdlib.h"
#include "ili9341.h"

int main(void) {
    stdio_init_all();
    tft_init();

    for (unsigned score = 0; ; score = (score + 1) % 8) {
        char line[32];
        tft_fill(TFT_BLACK);
        tft_text(16, 20, "PLAYER TWO", 4, TFT_CYAN, TFT_BLACK);
        tft_text(16, 65, "SPI BENCH MENU", 2, TFT_WHITE, TFT_BLACK);
        puts("SPI bench: TFT menu, score, and stats demo");
        sleep_ms(2000);

        tft_fill(TFT_BLACK);
        tft_text(16, 20, "DEMO SCORE", 3, TFT_YELLOW, TFT_BLACK);
        snprintf(line, sizeof line, "P1 %u  P2 %u", score, 7 - score);
        tft_text(16, 70, line, 3, TFT_WHITE, TFT_BLACK);
        sleep_ms(2000);

        tft_fill(TFT_BLACK);
        tft_text(16, 20, "DEMO STATS", 3, TFT_CYAN, TFT_BLACK);
        tft_text(16, 70, "BEST RALLY 12", 2, TFT_WHITE, TFT_BLACK);
        tft_text(16, 105, "TOTAL HITS 24", 2, TFT_WHITE, TFT_BLACK);
        sleep_ms(2000);
    }
}

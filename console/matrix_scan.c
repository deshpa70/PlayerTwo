//Standalone matrix check. Uses the same driver and pins as the console game.
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hub75.h"

static void draw_markers(void) {
    hub75_clear();
    hub75_rect(0, 0, 3, 3, C_RED);
    hub75_rect(MATRIX_W - 3, 0, 3, 3, C_GREEN);
    hub75_rect(0, MATRIX_H - 3, 3, 3, C_BLUE);
    hub75_rect(MATRIX_W - 3, MATRIX_H - 3, 3, 3, C_YELLOW);
    hub75_rect(MATRIX_W / 2 - 1, MATRIX_H / 2 - 1, 2, 2, C_WHITE);
}

int main(void) {
    hub75_init();
    multicore_launch_core1(hub75_core1_entry);
    draw_markers();
    hub75_present();
    sleep_ms(2000);

    for (;;) {
        for (int x = 0; x < MATRIX_W; x++) {
            draw_markers();
            hub75_rect(x, 4, 1, MATRIX_H - 8, C_CYAN);
            hub75_present();
            sleep_ms(40);
        }
    }
}

//HUB75 64x32 (1/16 scan) driver; PIO shifts pixel data, core 1 runs refresh loop
#include "hub75.h"
#include "pins.h"
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hub75.pio.h"

#define PIO_INST pio0
#define SM 0
#define ROW_HOLD_US 35//per-row on time->brightness / flicker trade-off
#define HALF_H (MATRIX_H / 2)

static uint8_t fb[2][MATRIX_W * MATRIX_H];
static volatile int front = 0;
static int back = 1;

void hub75_init(void) {
    uint offset = pio_add_program(PIO_INST, &hub75_data_program);
    hub75_data_program_init(PIO_INST, SM, offset, HUB75_DATA_BASE, HUB75_CLK, 4.0f);

    uint32_t mask = (0xFu << HUB75_ADDR_BASE) | (1u << HUB75_LAT) | (1u << HUB75_OE);
    gpio_init_mask(mask);
    gpio_set_dir_out_masked(mask);
    gpio_put(HUB75_OE, 1);
    gpio_put(HUB75_LAT, 0);
    hub75_clear();
    hub75_present();
}

void hub75_clear(void) { for (int i = 0; i < MATRIX_W * MATRIX_H; i++) fb[back][i] = 0; }

void hub75_pixel(int x, int y, uint8_t c) {
    if ((unsigned)x >= MATRIX_W || (unsigned)y >= MATRIX_H) return;
    fb[back][y * MATRIX_W + x] = c & 7;
}

void hub75_rect(int x, int y, int w, int h, uint8_t c) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) hub75_pixel(x + i, y + j, c);
}

void hub75_present(void) { front = back; back ^= 1; }

void hub75_core1_entry(void) {
    while (true) {
        const uint8_t *f = fb[front];//latch buffer once per frame
        for (int row = 0; row < HALF_H; row++) {
            const uint8_t *top = &f[row * MATRIX_W];
            const uint8_t *bot = &f[(row + HALF_H) * MATRIX_W];
            for (int x = 0; x < MATRIX_W; x += 4) {
                uint32_t w = 0;
                for (int k = 0; k < 4; k++)
                    w |= (uint32_t)((top[x + k] & 7) | ((bot[x + k] & 7) << 3)) << (8 * k);
                pio_sm_put_blocking(PIO_INST, SM, w);
            }
            while (!pio_sm_is_tx_fifo_empty(PIO_INST, SM)) tight_loop_contents();
            busy_wait_us(2);//let last word finish shifting

            gpio_put(HUB75_OE, 1);//blank
            gpio_put_masked(0xFu << HUB75_ADDR_BASE, (uint32_t)row << HUB75_ADDR_BASE);
            gpio_put(HUB75_LAT, 1);
            gpio_put(HUB75_LAT, 0);
            gpio_put(HUB75_OE, 0);//light up this row
            busy_wait_us(ROW_HOLD_US);
        }
    }
}
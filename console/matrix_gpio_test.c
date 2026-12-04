#include "pico/stdlib.h"
#include "pins.h"

#ifndef MATRIX_TEST_ADDRESS_BITS
#define MATRIX_TEST_ADDRESS_BITS 4
#endif

int main(void) {
    const unsigned row_pairs = 1u << MATRIX_TEST_ADDRESS_BITS;
    const uint32_t rgb = HUB75_DATA_MASK;
    const uint32_t address = (row_pairs - 1u) << HUB75_ADDR_BASE;
    const uint32_t outputs = rgb | address | (1u << HUB75_CLK) |
                             (1u << HUB75_LAT) | (1u << HUB75_OE);
    gpio_init_mask(outputs);
    gpio_put(HUB75_OE, 1);
    gpio_set_dir_out_masked(outputs);

    const uint64_t start = time_us_64();
    while (true) {
        unsigned channel = ((time_us_64() - start) / 1000000u) % 3u;
        uint32_t color = hub75_rgb_pins(0x09u << channel);
        for (unsigned row = 0; row < row_pairs; ++row) {
            gpio_put(HUB75_OE, 1);
            gpio_put_masked(rgb, color);
            for (unsigned col = 0; col < 64; ++col) {
                gpio_put(HUB75_CLK, 1);
                busy_wait_us(1);
                gpio_put(HUB75_CLK, 0);
                busy_wait_us(1);
            }
            gpio_put_masked(address, row << HUB75_ADDR_BASE);
            busy_wait_us(1);
            gpio_put(HUB75_LAT, 1);
            busy_wait_us(1);
            gpio_put(HUB75_LAT, 0);
            gpio_put(HUB75_OE, 0);
            busy_wait_us(50);
        }
    }
}

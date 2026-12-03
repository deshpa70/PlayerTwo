//Standalone bench test using the same I2C setup as the game controller.
#define main controller_game_main
#include "main.c"
#undef main
#include <stdio.h>

int main(void) {
    stdio_init_all();
    i2c_init(I2C_PORT, 400000);
    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);
    sleep_ms(1000);

    while (true) {
        uint8_t status, id;
        bool driver_read = reg_read(DRV2605_ADDR, 0, &status, 1);
        bool sensor_read = reg_read(BNO055_ADDR, BNO_CHIP_ID, &id, 1);
        printf("\nController test: SDA GP4, SCL GP5\n");
        if (driver_read) {
            printf("DRV2605L 0x5A status: 0x%02X, device ID: %u\n",
                   status, status >> 5);
            bool setup = drv_init();
            bool played = setup && drv_play(FX_SCORE);
            printf("Driver setup: %s, buzz command: %s\n",
                   setup ? "OK" : "FAILED", played ? "OK" : "FAILED");
        } else {
            printf("DRV2605L 0x5A: NO RESPONSE\n");
        }
        if (sensor_read) {
            printf("BNO055 0x28 chip ID: 0x%02X (expected A0)\n", id);
        } else {
            printf("BNO055 0x28: NO RESPONSE\n");
        }
        fflush(stdout);
        sleep_ms(2000);
    }
}

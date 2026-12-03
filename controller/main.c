//Player Two-handheld controller firmware (build once, flash on both controllers)
//BNO055 IMU over I2C->tilt angle
//DRV2605L haptic driver over I2C->vibration motor
//UART to console:sends tilt @100 Hz, receives haptic commands + heartbeat
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/uart.h"
#include "protocol.h"
#ifdef CONTROLLER_BENCH
#include <stdio.h>
#include "pico/stdio_usb.h"
#endif

//pin map shared by both handheld Protons
#define I2C_PORT i2c0
#define PIN_SDA 4
#define PIN_SCL 5
#define UART_PORT uart1
#define PIN_UART_TX 8//->console RX
#define PIN_UART_RX 9//<-console TX

#define BNO055_ADDR 0x28
#define DRV2605_ADDR 0x5A
#define LINK_TIMEOUT_US 500000

//tiny I2C helpers
static bool reg_write(uint8_t addr, uint8_t reg, uint8_t val) {
    uint8_t b[2] = {reg, val};
    return i2c_write_timeout_us(I2C_PORT, addr, b, 2, false, 5000) == 2;
}

static bool reg_read(uint8_t addr, uint8_t reg, uint8_t *buf, size_t len) {
    if (i2c_write_timeout_us(I2C_PORT, addr, &reg, 1, true, 5000) != 1) {
        return false;
    }

    return i2c_read_timeout_us(I2C_PORT, addr, buf, len, false, 5000) == (int)len;
}

//BNO055
#define BNO_CHIP_ID 0x00
#define BNO_ROLL_LSB 0x1C
#define BNO_SYS_STATUS 0x39
#define BNO_UNIT_SEL 0x3B
#define BNO_OPR_MODE 0x3D
#define BNO_PWR_MODE 0x3E
#define BNO_PAGE_ID 0x07
#define BNO_MODE_CONFIG 0x00
#define BNO_MODE_IMUPLUS 0x08//accel+gyro fusion, no magnetometer (stable indoors)

static bool bno_init(void) {
    uint8_t id;
    if (!reg_read(BNO055_ADDR, BNO_CHIP_ID, &id, 1) || id != 0xA0 ||
        !reg_write(BNO055_ADDR, BNO_OPR_MODE, BNO_MODE_CONFIG)) {
        return false;
    }
    sleep_ms(25);

    if (!reg_write(BNO055_ADDR, BNO_PAGE_ID, 0) ||
        !reg_write(BNO055_ADDR, BNO_PWR_MODE, 0x00)) {
        return false;
    }
    sleep_ms(10);

    if (!reg_write(BNO055_ADDR, BNO_UNIT_SEL, 0x80) || //degrees, default Android orientation
        !reg_write(BNO055_ADDR, BNO_OPR_MODE, BNO_MODE_IMUPLUS)) {
        return false;
    }
    //Allow fusion to start before the first sample, including after a reset.
    for (int i = 0; i < 50; i++) {
        uint8_t status;
        sleep_ms(10);
        if (!reg_read(BNO055_ADDR, BNO_SYS_STATUS, &status, 1)) return false;
        if (status == 5) return true;
    }
    return false;
}

//returns tilt in 1/100 degree; Euler LSB = 1/16 deg -> raw * 100/16
static bool bno_read_tilt(int16_t *cdeg) {
    uint8_t status, roll[2];
    if (!reg_read(BNO055_ADDR, BNO_SYS_STATUS, &status, 1) || status != 5 ||
        !reg_read(BNO055_ADDR, BNO_ROLL_LSB, roll, sizeof roll)) {
        return false;
    }

    int16_t raw = (int16_t)(roll[0] | (roll[1] << 8));
    *cdeg = (int16_t)((raw * 25) / 4);

    return true;
}

//DRV2605L
#define DRV_MODE 0x01
#define DRV_LIBRARY 0x03
#define DRV_WAVESEQ1 0x04
#define DRV_WAVESEQ2 0x05
#define DRV_GO 0x0C
#define DRV_FEEDBACK 0x1A
#define DRV_CONTROL3 0x1D

static bool drv_init(void) {
    uint8_t v;

    return reg_read(DRV2605_ADDR, 0x00, &v, 1) && (v >> 5) == 7 && //DRV2605L device ID
           reg_write(DRV2605_ADDR, DRV_MODE, 0x00) && //internal trigger
           reg_write(DRV2605_ADDR, DRV_FEEDBACK, 0x36) && //ERM motor
           reg_read(DRV2605_ADDR, DRV_CONTROL3, &v, 1) &&
           reg_write(DRV2605_ADDR, DRV_CONTROL3, v | 0x20) && //ERM open-loop
           reg_write(DRV2605_ADDR, DRV_LIBRARY, 1);//ERM library A
}

static bool drv_play(uint8_t effect) {
    return reg_write(DRV2605_ADDR, DRV_GO, 0) && //stop any previous effect
           reg_write(DRV2605_ADDR, DRV_WAVESEQ1, effect) &&
           reg_write(DRV2605_ADDR, DRV_WAVESEQ2, 0) && //end of sequence
           reg_write(DRV2605_ADDR, DRV_GO, 1);
}

//UART
static void uart_setup(void) {
    uart_init(UART_PORT, PP_BAUD);
    gpio_set_function(PIN_UART_TX, UART_FUNCSEL_NUM(UART_PORT, PIN_UART_TX));
    gpio_set_function(PIN_UART_RX, UART_FUNCSEL_NUM(UART_PORT, PIN_UART_RX));
    uart_set_format(UART_PORT, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(UART_PORT, true);
}

static void setup(void) {
    i2c_init(I2C_PORT, 400 * 1000);

    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);

    uart_setup();
}

#ifdef CONTROLLER_BENCH
static void tilt_test(void) {
    int16_t flat, left, right, center;
    puts("Hold the controller flat for the baseline (3 seconds).");
    sleep_ms(3000);
    if (!bno_init() || !bno_read_tilt(&flat)) {
        puts("[FAIL] BNO055 initialization/read. Check 3V3, GND, GP4 SDA and GP5 SCL.");
        return;
    }
    puts("[PASS] BNO055 responding. Roll left and hold (3 seconds).");
    sleep_ms(3000);
    if (!bno_read_tilt(&left)) goto read_failed;
    puts("Roll right and hold (3 seconds).");
    sleep_ms(3000);
    if (!bno_read_tilt(&right)) goto read_failed;
    puts("Return to the original flat position (3 seconds).");
    sleep_ms(3000);
    if (!bno_read_tilt(&center)) goto read_failed;
    int l = left - flat, r = right - flat, c = center - flat;
    printf("        Left %+d | Right %+d | Center %+d (0.01 degrees from baseline)\n", l, r, c);
    puts(((l <= -1000 && r >= 1000) || (l >= 1000 && r <= -1000))
         ? "[PASS] Opposite roll directions (at least 10 degrees each)."
         : "[FAIL] Roll directions. Check sensor mounting and try rolling farther.");
    puts(c >= -500 && c <= 500 ? "[PASS] Center within 5 degrees."
                               : "[FAIL] Center differs by more than 5 degrees.");
    return;

read_failed:
    puts("[FAIL] Lost BNO055 readings. Check the I2C connections.");
}

static void uart_test(void) {
    while (uart_is_readable(UART_PORT)) uart_getc(UART_PORT);
    for (unsigned seq = 0; seq < 100; seq++) {
        uint8_t packet[PP_FRAME_LEN];
        pp_parser_t parser = {0};
        pp_frame_t frame = {0};
        pp_encode(packet, PP_TILT, 0x48, 0xF4, seq);
        uint64_t start = time_us_64();
        uart_write_blocking(UART_PORT, packet, sizeof packet);
        bool received = false;
        while (time_us_64() - start < 10000 && !received) {
            if (uart_is_readable(UART_PORT)) {
                received = pp_parse_byte(&parser, uart_getc(UART_PORT), &frame);
            }
        }
        if (!received || frame.type != PP_TILT || frame.a != 0x48 ||
            frame.b != 0xF4 || frame.seq != seq) {
            printf("[FAIL] UART frame %u. Check the GP8 to GP9 loopback jumper.\n", seq);
            return;
        }
        sleep_until(from_us_since_boot(start + 10000));
    }
    puts("[PASS] Received 100 valid loopback frames at 10 ms intervals.");
}

int main(void) {
    stdio_init_all();
    setup();
    while (!stdio_usb_connected()) sleep_ms(20);
    while (true) {
        puts("\nPlayerTwo | Controller bench");
        puts("1  Wiring checklist    2  I2C and tilt    3  Rumble    4  UART loopback");
        puts("Select 1-4.");
        int key;
        do { key = getchar(); } while (key < '1' || key > '4');
        switch (key) {
        case '1':
            puts("[MANUAL] Power off before wiring or checking continuity.");
            puts("Verify both breakout grounds and GP4->SDA, GP5->SCL.");
            puts("Check for shorts and verify supply polarity and 3.3 V with a meter.");
            puts("Connect the motor only to the DRV2605L motor outputs.");
            puts("Console link: cross TX/RX and share ground. See docs/wiring.md.");
            break;
        case '2':
            tilt_test();
            break;
        case '3':
            if (drv_init() && drv_play(FX_HIT)) {
                puts("[PASS] DRV2605L accepted rumble command.");
                puts("[MANUAL] Feel one brief vibration. If absent, check motor wiring.");
            } else {
                puts("[FAIL] DRV2605L I2C. Check supply, ground, SDA and SCL.");
            }
            break;
        case '4':
            puts("A GP8->GP9 jumper must already be installed with console disconnected.");
            puts("If not installed, power off, add it, then reopen the menu.");
            puts("Press L to test or X to return.");
            do { key = getchar(); } while (key != 'l' && key != 'L' && key != 'x' && key != 'X');
            if (key == 'l' || key == 'L') uart_test();
            break;
        }
    }
}
#else
int main(void) {
    setup();
    bool imu_ok = false;
    sleep_ms(1);//DRV2605L requires at least 250 us after power-up
    bool drv_ok = drv_init();

    if (drv_ok) {
        drv_ok = drv_play(FX_HIT);//power-on blip
    }

    pp_parser_t parser = {0};
    uint8_t seq = 0;

    uint64_t last_ping = 0;
    uint64_t next_tx = time_us_64();

    while (true) {
        uint64_t now = time_us_64();

        //receive:haptic commands + heartbeat from console
        while (uart_is_readable(UART_PORT)) {
            pp_frame_t f;

            if (pp_parse_byte(&parser, uart_getc(UART_PORT), &f)) {
                if (f.type == PP_PING) {
                    last_ping = now;
                } else if (f.type == PP_HAPTIC) {
                    drv_ok = (drv_ok || drv_init()) && drv_play(f.a);
                    last_ping = now;
                }
            }
        }

        //100 Hz:read IMU, transmit tilt
        if (now >= next_tx) {
            next_tx += 10000;

            if (next_tx < now) {
                next_tx = now + 10000;
            }

            if (!imu_ok) {
                imu_ok = bno_init();
                next_tx = time_us_64() + (imu_ok ? 10000 : 500000);
                continue;
            }

            int16_t tilt;
            if (bno_read_tilt(&tilt)) {
                uint8_t pkt[PP_FRAME_LEN];

                pp_encode(
                    pkt,
                    PP_TILT,
                    (uint8_t)(tilt & 0xFF),
                    (uint8_t)((uint16_t)tilt >> 8),
                    seq++
                );

                uart_write_blocking(UART_PORT, pkt, PP_FRAME_LEN);
            } else {
                imu_ok = false;
                next_tx = now + 500000;
            }
        }

        //link status:controller notices if console cable gone
        bool linked = (last_ping != 0) && (now - last_ping < LINK_TIMEOUT_US);
        (void)linked;
    }
}
#endif

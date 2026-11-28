//Player Two-handheld controller firmware (build once, flash on both controllers)
//BNO055 IMU over I2C->tilt angle
//DRV2605L haptic driver over I2C->vibration motor
//UART to console:sends tilt @100 Hz, receives haptic commands + heartbeat
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/uart.h"
#include "protocol.h"

//pin map (need to edit for Proton wiring)
#define I2C_PORT i2c0
#define PIN_SDA 4
#define PIN_SCL 5
#define UART_PORT uart1
#define PIN_UART_TX 8//->console RX
#define PIN_UART_RX 9//<-console TX

//which Euler axis maps to paddle:2 = roll, 4 = pitch (byte offset into heading/roll/pitch)
#define TILT_AXIS_OFFSET 2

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
#define BNO_EULER 0x1A
#define BNO_OPR_MODE 0x3D
#define BNO_PWR_MODE 0x3E
#define BNO_PAGE_ID 0x07
#define BNO_MODE_CONFIG 0x00
#define BNO_MODE_IMUPLUS 0x08//accel+gyro fusion, no magnetometer (stable indoors)

static bool bno_init(void) {
    uint8_t id = 0;

    for (int i = 0; i < 20; i++) {//BNO055 needs ~650 ms to boot
        if (reg_read(BNO055_ADDR, BNO_CHIP_ID, &id, 1) && id == 0xA0) {
            break;
        }
        sleep_ms(100);
    }

    if (id != 0xA0) {
        return false;
    }

    reg_write(BNO055_ADDR, BNO_OPR_MODE, BNO_MODE_CONFIG);
    sleep_ms(25);

    reg_write(BNO055_ADDR, BNO_PAGE_ID, 0);
    reg_write(BNO055_ADDR, BNO_PWR_MODE, 0x00);// normal power
    sleep_ms(10);

    reg_write(BNO055_ADDR, BNO_OPR_MODE, BNO_MODE_IMUPLUS);
    sleep_ms(25);

    return true;
}

//returns tilt in 1/100 degree; Euler LSB = 1/16 deg -> raw * 100/16
static bool bno_read_tilt(int16_t *cdeg) {
    uint8_t e[6];

    if (!reg_read(BNO055_ADDR, BNO_EULER, e, 6)) {
        return false;
    }

    int16_t raw = (int16_t)(e[TILT_AXIS_OFFSET] | (e[TILT_AXIS_OFFSET + 1] << 8));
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

    if (!reg_read(DRV2605_ADDR, 0x00, &v, 1)) {
        return false;//status register
    }

    reg_write(DRV2605_ADDR, DRV_MODE, 0x00);//out of standby, internal trigger
    reg_write(DRV2605_ADDR, DRV_FEEDBACK, 0x36);//N_ERM_LRA = 0->ERM motor

    if (reg_read(DRV2605_ADDR, DRV_CONTROL3, &v, 1)) {
        reg_write(DRV2605_ADDR, DRV_CONTROL3, v | 0x20);//ERM open-loop
    }

    reg_write(DRV2605_ADDR, DRV_LIBRARY, 1);//ERM library A

    return true;
}

static void drv_play(uint8_t effect) {
    reg_write(DRV2605_ADDR, DRV_WAVESEQ1, effect);
    reg_write(DRV2605_ADDR, DRV_WAVESEQ2, 0);//end of sequence
    reg_write(DRV2605_ADDR, DRV_GO, 1);
}

//UART
static void uart_setup(void) {
    uart_init(UART_PORT, PP_BAUD);
    gpio_set_function(PIN_UART_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_UART_RX, GPIO_FUNC_UART);
    uart_set_format(UART_PORT, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(UART_PORT, true);
}

int main(void) {
    i2c_init(I2C_PORT, 400 * 1000);

    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);

    uart_setup();

    bool imu_ok = bno_init();
    bool drv_ok = drv_init();

    if (drv_ok) {
        drv_play(FX_HIT);//power-on blip
    }

    pp_parser_t parser = {0};
    uint8_t seq = 0;
    uint8_t imu_fail = 0;
    int16_t tilt = 0;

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
                } else if (f.type == PP_HAPTIC && drv_ok) {
                    drv_play(f.a);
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
            } else if (bno_read_tilt(&tilt)) {
                imu_fail = 0;
            } else if (++imu_fail > 20) {
                imu_ok = false;
                imu_fail = 0;//re-init if unplugged/glitched
            }

            if (imu_ok) {
                uint8_t pkt[PP_FRAME_LEN];

                pp_encode(
                    pkt,
                    PP_TILT,
                    (uint8_t)(tilt & 0xFF),
                    (uint8_t)((uint16_t)tilt >> 8),
                    seq++
                );

                uart_write_blocking(UART_PORT, pkt, PP_FRAME_LEN);
            }
        }

        //link status:controller notices if console cable gone
        bool linked = (last_ping != 0) && (now - last_ping < LINK_TIMEOUT_US);
        (void)linked;
    }
}
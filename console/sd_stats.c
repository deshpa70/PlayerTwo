//microSD over SPI (SPI mode, SDHC/SDXC); persistent stats stored as raw 512-byte
//block-USE DEDICATED CARD (doesn't create FAT file); swap in FatFs for CSV files.
#include "sd_stats.h"
#include "pins.h"
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include <string.h>
#include <stddef.h>

#define STATS_LBA 1000
#define STATS_MAGIC 0x32504C50u//"PLP2"

static bool sdhc = false, ready = false;

static inline void cs_lo(void) { gpio_put(PIN_SD_CS, 0); }
static inline void cs_hi(void) { gpio_put(PIN_SD_CS, 1); }
static uint8_t xfer(uint8_t b) { uint8_t r; spi_write_read_blocking(SD_SPI, &b, &r, 1); return r; }
static void end_cmd(void) { cs_hi(); xfer(0xFF); }

static uint8_t send_cmd(uint8_t cmd, uint32_t arg) {
    uint8_t crc = (cmd == 0) ? 0x95 : (cmd == 8) ? 0x87 : 0x01;
    xfer(0xFF);
    xfer(0x40 | cmd);
    xfer(arg >> 24); xfer(arg >> 16); xfer(arg >> 8); xfer(arg);
    xfer(crc);
    for (int i = 0; i < 16; i++) { uint8_t r = xfer(0xFF); if (!(r & 0x80)) return r; }
    return 0xFF;
}

bool sd_init(void) {
    ready = false;
    gpio_init(PIN_SD_CS); cs_hi(); gpio_set_dir(PIN_SD_CS, GPIO_OUT);
    spi_init(SD_SPI, 400000);
    gpio_set_function(PIN_SD_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SD_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SD_MISO, GPIO_FUNC_SPI);
    for (int i = 0; i < 10; i++) xfer(0xFF);//>74 clocks with CS high

    cs_lo(); uint8_t r = send_cmd(0, 0); end_cmd();
    if (r != 1) return false;

    cs_lo(); r = send_cmd(8, 0x1AA);
    uint8_t echo[4] = {0};
    if (r == 1) for (int i = 0; i < 4; i++) echo[i] = xfer(0xFF);
    end_cmd();
    if (r != 1 || (echo[2] & 0x0F) != 1 || echo[3] != 0xAA) return false;//only SD v2+ cards supported

    bool ok = false;
    for (int i = 0; i < 1000 && !ok; i++) {
        cs_lo(); r = send_cmd(55, 0); end_cmd();
        if (r > 1) return false;
        cs_lo(); r = send_cmd(41, 0x40000000); end_cmd();
        if (r > 1) return false;
        if (r == 0) ok = true; else sleep_ms(1);
    }
    if (!ok) return false;

    cs_lo(); r = send_cmd(58, 0);
    uint8_t ocr[4];
    for (int i = 0; i < 4; i++) ocr[i] = xfer(0xFF);
    end_cmd();
    if (r != 0 || !(ocr[0] & 0x80)) return false;
    sdhc = (ocr[0] & 0x40) != 0;
    if (!sdhc) {
        cs_lo(); r = send_cmd(16, 512); end_cmd();
        if (r != 0) return false;
    }

    ready = true;
    return true;
}

static bool read_block(uint32_t lba, uint8_t *buf) {
    spi_set_baudrate(SD_SPI, 10000000);
    cs_lo();
    if (send_cmd(17, sdhc ? lba : lba * 512) != 0) { end_cmd(); return false; }
    uint8_t t = 0xFF;
    uint64_t start = time_us_64();
    while (t == 0xFF && time_us_64() - start < 100000) t = xfer(0xFF);
    if (t != 0xFE) { end_cmd(); return false; }
    spi_read_blocking(SD_SPI, 0xFF, buf, 512);
    xfer(0xFF); xfer(0xFF);
    end_cmd();
    return true;
}

static bool write_block(uint32_t lba, const uint8_t *buf) {
    spi_set_baudrate(SD_SPI, 10000000);
    cs_lo();
    if (send_cmd(24, sdhc ? lba : lba * 512) != 0) { end_cmd(); return false; }
    xfer(0xFF);
    xfer(0xFE);
    spi_write_blocking(SD_SPI, buf, 512);
    xfer(0xFF); xfer(0xFF);
    bool ok = (xfer(0xFF) & 0x1F) == 0x05;
    uint64_t start = time_us_64();
    while (ok && xfer(0xFF) != 0xFF) {
        if (time_us_64() - start >= 500000) ok = false;
    }
    end_cmd();
    if (!ok) return false;

    cs_lo();
    ok = send_cmd(13, 0) == 0 && xfer(0xFF) == 0;//R2 programming status
    end_cmd();
    return ok;
}

static uint32_t checksum(const stats_t *s) {
    const uint8_t *p = (const uint8_t *)s;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < offsetof(stats_t, checksum); i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

bool stats_load(stats_t *s) {
    memset(s, 0, sizeof *s);
    if (!ready) return false;
    static uint8_t blk[512];
    if (!read_block(STATS_LBA, blk)) {
        ready = false;//preserve existing totals if the boot read failed
        return false;
    }
    stats_t tmp; memcpy(&tmp, blk, sizeof tmp);
    if (tmp.magic != STATS_MAGIC || tmp.checksum != checksum(&tmp)) return false;
    *s = tmp;
    return true;
}

bool stats_save(const stats_t *s) {
    if (!ready) return false;
    static uint8_t blk[512];
    memset(blk, 0, sizeof blk);
    stats_t tmp = *s;
    tmp.magic = STATS_MAGIC;
    tmp.checksum = checksum(&tmp);
    memcpy(blk, &tmp, sizeof tmp);
    return write_block(STATS_LBA, blk);
}
//Player Two console pin map (Proton GP labels)
#pragma once
#include <stdint.h>

//HUB75 64x32 RGB matrix
#define HUB75_DATA_BASE 2
#ifndef HUB75_G1
#define HUB75_G1 15
#endif
#define HUB75_DATA_MASK ((0x3du << HUB75_DATA_BASE) | (1u << HUB75_G1))
#define HUB75_CLK 8
#define HUB75_ADDR_BASE 9//A B C D on GP9..12
#define HUB75_LAT 13
#define HUB75_OE 14//active low

static inline uint32_t hub75_rgb_pins(uint32_t rgb) {
    return ((rgb & 0x3du) << HUB75_DATA_BASE) |
           (((rgb >> 1) & 1u) << HUB75_G1);
}

//controller UARTs (cross-wire TX<->RX, share ground)
#define CTRL1_UART uart0
#define CTRL1_TX 28
#define CTRL1_RX 29
#define CTRL2_UART uart1
#define CTRL2_TX 36
#define CTRL2_RX 37

//TFT display header (SPI0)
#define TFT_SPI spi0
#define PIN_TFT_CS 17
#define PIN_TFT_SCK 18
#define PIN_TFT_MOSI 19
#define PIN_TFT_DC 20
#define PIN_TFT_RST 16

//microSD header (SPI1)
#define SD_SPI spi1
#define PIN_SD_MISO 40
#define PIN_SD_CS 41
#define PIN_SD_SCK 42
#define PIN_SD_MOSI 43

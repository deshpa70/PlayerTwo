//Player Two console pin map (Proton GP labels)
#pragma once

//HUB75 64x32 RGB matrix
#define HUB75_DATA_BASE 2//R1 G1 B1 R2 G2 B2 on GP2..7
#define HUB75_CLK 8
#define HUB75_ADDR_BASE 9//A B C D on GP9..12
#define HUB75_LAT 13
#define HUB75_OE 14//active low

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

//Player Two console-pin map (need to change to match Proton wiring)
#pragma once

//HUB75 64x32 RGB matrix (GPIO 0..12)
#define HUB75_DATA_BASE 0//R1 G1 B1 R2 G2 B2 on GPIO 0..5 (must be consecutive)
#define HUB75_CLK 6
#define HUB75_ADDR_BASE 7//A B C D on GPIO 7..10 (consecutive)
#define HUB75_LAT 11
#define HUB75_OE 12//active low

//controller UARTs (cross-wire TX<->RX, share ground)
#define CTRL1_UART uart0
#define CTRL1_TX 16
#define CTRL1_RX 17
#define CTRL2_UART uart1
#define CTRL2_TX 20
#define CTRL2_RX 21

//SPI1 shared by TFT (ST7735) and microSD 
#define SPI_PORT spi1
#define PIN_SPI_SCK 26
#define PIN_SPI_MOSI 27
#define PIN_SPI_MISO 28
#define PIN_TFT_CS 22
#define PIN_TFT_DC 23
#define PIN_TFT_RST 24
#define PIN_SD_CS 25
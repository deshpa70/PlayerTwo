# Player Two wiring

Use the GP numbers printed on the Proton. The kit display target is Purdue's MSP2202 with an ILI9341 controller. This map has been checked against the RP2350B pin functions. Electrical operation still needs a bench test.

## Console Proton

| Connector or signal | Console pins in the same order |
|---|---|
| HUB75 input R1, G1, B1, R2, G2, B2 | GP2, GP3, GP4, GP5, GP6, GP7 |
| HUB75 CLK | GP8 |
| HUB75 A, B, C, D | GP9, GP10, GP11, GP12 |
| HUB75 LAT (STB), OE | GP13, GP14 |
| TFT header nRESET, CS, SCK, SDI (MOSI), DC | GP16, GP17, GP18, GP19, GP20 |
| SD header SD_MISO, SD_CS, SD_CLK, SD_MOSI | GP40, GP41, GP42, GP43 |

**Matrix.** Connect the thirteen signals to the HUB75 **input** through the planned 3.3 V to 5 V buffers (two 74AHCT245s, or a buffered adapter). Power the panel at its power connector with a regulated 5 V supply rated for at least 4 A. Connect supply, buffer, panel, and console grounds together. [Panel specification](https://www.adafruit.com/product/2279) · [HUB75 buffer reference](https://learn.adafruit.com/adafruit-triple-led-matrix-bonnet-for-raspberry-pi-with-hub75/pinouts)

**TFT and SD.** On the TFT header, connect VCC and LED to 3V3 and GND to ground. Place 0.1 µF and 10 µF across the supply near the display. Leave TFT SDO open. On the separate SD header, connect a 10 kΩ pull-up from SD_MISO to 3V3 and leave FLASH_CS open. The TFT uses SPI0 at 12 MHz. SD uses SPI1 and starts at 400 kHz. [Purdue MSP2202 guide](https://github.com/ece362-purdue/proton-labs/blob/main/project-lcd/README.md) · [Purdue wiring diagram](https://raw.githubusercontent.com/ece362-purdue/proton-labs/main/project-lcd/images/wiring.png)

## Matrix bench test

1. Connect the console and panel using the table above. Only these two devices are needed.
2. After the README's console CMake setup, run `cmake --build console/build --target matrix_scan`. Flash `console/build/matrix_scan.uf2` onto the console Proton.
3. Face the panel. For two seconds, check for red and green upper corners, blue and yellow lower corners, and a white center mark. Then watch the cyan vertical line move through all 64 columns and repeat. It should stay straight across the center seam; the corners should stay steady.

With a logic analyzer, expect 64 CLK rising edges per LAT pulse, row addresses 0–15 in order, and OE high while LAT is pulsed. Flash `player_two_console.uf2` to return to the game. The two cores exchange frame ownership using SDK semaphores. [Pico SDK synchronization](https://www.raspberrypi.com/documentation/pico-sdk/high_level.html#pico_sync) · [RP2350 datasheet, PIO](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf)

## Both handheld Protons

| Handheld pin | Connection |
|---|---|
| GP4, GP5 | SDA, SCL on both the BNO055 and DRV2605L (I2C0) |
| 3V3, GND | VIN and GND on both breakouts |
| GP8 (UART1 TX), GP9 (UART1 RX) | Player cable as listed below |
| DRV2605L motor + and − | Local vibration motor leads |

Each handheld has its own bus. Leave the BNO055 at its default 0x28 address; the haptic driver uses 0x5A. Both Adafruit breakouts provide I2C pull-ups. [BNO055 pinout](https://learn.adafruit.com/adafruit-bno055-absolute-orientation-sensor/pinouts) · [DRV2605L pinout](https://learn.adafruit.com/adafruit-drv2605-haptic-controller-breakout/pinouts)

| Link | Tilt to console | Haptic commands to handheld |
|---|---|---|
| Player 1 | Handheld GP8 TX → console GP29 RX | Console GP28 TX → handheld GP9 RX |
| Player 2 | Handheld GP8 TX → console GP37 RX | Console GP36 TX → handheld GP9 RX |

Connect a ground wire on each cable. With each Proton powered by USB, the player cable carries TX, RX, and ground. Both links use 115200 baud, 8 data bits, no parity, and one stop bit. GP0/GP1 are free for the probe connection. The console already uses both hardware UARTs for gameplay, so keep UART stdio disabled on game links.

## Handheld tilt bench test

1. Wire one Proton and BNO055 as above and flash `controller/build/player_two_controller.uf2`. For this test the haptic motor and console can stay disconnected.
2. Connect a logic analyzer to handheld GP8 (TX) and GND. Decode UART at 115200 baud, 8N1. Each tilt packet is six bytes: `A5 01 low high seq crc`. Read `low high` as a signed little-endian value in hundredths of a degree.
3. Hold the breakout flat, then roll it slowly in both directions. Expect near zero at level, about +3000 at +30° (`B8 0B`), and about −3000 at −30° (`48 F4`). Holding still should continue to produce packets about 10 ms apart. With the sensor absent at power-up, expect silence on GP8. Restore wiring with power off and repeat.

Register addresses, fusion mode, mode-switch times and roll scaling follow Bosch sections 3.3, 3.6.5.4 and 4.3. The driver uses Pico SDK I2C transfers with a repeated start and a 5 ms timeout per transfer. [Bosch BNO055 datasheet, rev. 1.8](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bno055-ds000.pdf) · [Pico SDK I2C API](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html#hardware_i2c)

## One-paddle bench test

1. With power off, connect the matrix to the console and the BNO055 to one handheld. Connect handheld GP8 TX → console GP29 RX, console GP28 TX → handheld GP9 RX, and GND → GND.
2. Flash `console/build/player_two_console.uf2` on the console and `controller/build/player_two_controller.uf2` on the handheld. Leave player 2 disconnected.
3. Stay in the menu. Hold the sensor level, then roll it to about −30° and +30°. The red left paddle should settle at center, top, and bottom respectively. Hold each angle briefly and check that it stays there. The cyan right paddle and white ball should stay centered throughout.

## Two-player match bench test

1. Flash the game UF2 on the console and the same controller UF2 on both handhelds. Keep the player 1 cable in place. For player 2 connect handheld GP8 TX → console GP37 RX, console GP36 TX → handheld GP9 RX, and GND → GND.
2. In the menu, tilt each controller separately. Player 1 moves the red left paddle and player 2 moves the cyan right paddle. Both players then hold a roll greater than 40° in either direction for about one second and return to level. Look for 0–0 and the opening serve.
3. Return the ball with each paddle, then let each player score. A miss on the left should increment the cyan score on the right, and vice versa. Play to seven and check the final score. After two seconds, repeat the hold to return to the menu; release and repeat to start a new match at 0–0.

## Disconnect and resume bench test

1. Start a two-player rally with the game firmware. Pull the player 1 UART cable while both boards stay powered. After about 250 ms the matrix should show pause bars. Tilt player 2 and check that the paddles, ball, and score stay frozen.
2. Reconnect player 1. Both controllers must send valid tilt for one continuous second before the bars disappear. After a further half-second the ball should move from the same position, with the same score.
3. Repeat with player 2. Then pull both cables and reconnect just one: the game should remain paused until the second link also returns.

## Paddle-hit vibration bench test

1. With power off, wire each handheld as shown above. Connect its motor to the DRV2605L motor outputs. Flash the same controller UF2 on both handhelds. Each should click once at startup.
2. Start a match and return the ball with the red paddle. Feel for one click on player 1 only. Repeat with the cyan paddle for player 2. A wall bounce should be silent on both. Scoring and match end have their own effects.

The mini disc is an ERM motor. The firmware uses ERM open-loop mode, library A and effect 1 (strong click). [TI DRV2605L datasheet, ERM open-loop setup and waveform library](https://www.ti.com/lit/ds/symlink/drv2605l.pdf) · [Adafruit mini motor disc](https://www.adafruit.com/product/1201)

## Pin-selection references

Purdue identifies GP21 and GP26 as debounced inputs and GP22–25 as LED pins. The project leaves all six free. Peripheral assignments were checked against the RP2350 SDK register definitions, including the high-numbered pins available on the Proton's B variant. [Proton features](https://ece362-purdue.github.io/proton-labs/) · [Proton header diagram](https://ece362-purdue.github.io/proton-labs/assets/Proton%20Pinout%20Diagram.pdf) · [RP2350 datasheet](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf) · [SDK GPIO function table](https://github.com/raspberrypi/pico-sdk/blob/2.2.0/src/rp2350/hardware_regs/include/hardware/regs/io_bank0.h)

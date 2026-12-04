# Player Two | Team handoff

One handheld Proton reads a tilt sensor and drives a vibration motor. You control the red paddle on the left, and the console controls the cyan paddle on the right. The console draws the court on the RGB matrix and shows the menu, score and statistics on the TFT.

For assembly and signoff, use [Player Two | Wiring and bench checks](docs/wiring.md). Run `sh tests/run-solo.sh` to check one-controller start, CPU paddle movement, disconnect recovery, scoring and haptic routing on a host computer.

## Where to work and what changed

| Area | Files | Changes the team should know |
|---|---|---|
| Board and pins · steps 1–2 | `common/proton.h`, `console/pins.h`, both CMake projects | Both builds target the RP2350B with 16 MB flash. Console TFT and SD use separate SPI ports. Startup levels and the shared hit-effect name were corrected. |
| RGB matrix · step 3 | `console/hub75.c`, `hub75.h`, `hub75.pio`, `matrix_scan.c` | PIO clocks 64 columns per row pair. Core 1 switches display buffers between full scans. The diagnostic checks colors, row order and motion. |
| Handheld · steps 4, 5, 8 | `controller/main.c`, `common/protocol.h` | The handheld sends signed roll angles. It vibrates on player paddle returns and player points. The driver checks I2C writes and retries setup on a later command if needed. |
| Match and link · steps 5–7 | `console/main.c` | Hold the handheld past 5° for about a second to start a match against the CPU. A 10° tilt reaches either paddle limit. First to seven wins. Play pauses after 120 ms without packets or 3 seconds at the same tilt. Reconnect or move the handheld to resume. |
| TFT · step 9 | `console/ili9341.c`, `ili9341.h`, UI in `console/main.c` | The 320 × 240 MSP2202 display shows the score above the live court during play. It also shows the menu, pause status and results. |
| Session stats · steps 10–11 | `console/main.c` | Games, wins, best rally and total hits stay in RAM until the console restarts. |

## Build and flash

With the debug probe attached to the board being programmed, PlatformIO can upload either game image.

```sh
platformio run -e proton --target upload
platformio run -e console --target upload
```

Use `proton` for the handheld and `console` for the game console.


Run these commands from the project root using the lab’s PlatformIO installation and Pico SDK 2.2.

```sh
export PICO_SDK_PATH="$HOME/.platformio/packages/framework-picosdk"
export PICO_TOOLCHAIN_PATH="$HOME/.platformio/packages/toolchain-gccarmnoneeabi"
cmake -S console -B console/build -G Ninja
cmake --build console/build --target player_two_console matrix_scan
cmake -S controller -B controller/build -G Ninja
cmake --build controller/build --target player_two_controller
```

| Board | Image to flash |
|---|---|
| Console for the matrix test | `console/build/matrix_scan.uf2` |
| Console for gameplay | `console/build/player_two_console.uf2` |
| Handheld | `controller/build/player_two_controller.uf2` |

For a standalone TFT check, build `platformio run -e spi_bench` and flash its UF2. The TFT cycles through a menu, demo score, and demo stats with the SD slot empty. For a separate matrix wiring check with G1 on GP3 and only A/B/C address wires, build the CMake target `matrix_gpio_test_gp3_abc`. The gameplay image uses the matrix pin map in the wiring guide.

## What to show at checkoff

1. **PIO** — On the matrix, show the player and CPU paddles, the ball, and a point awarded to the opponent after a miss.
2. **I2C** — Tilt the controller to move the red paddle. Feel a buzz when you return the ball and when you score.
3. **SPI** — Show the TFT menu before play, compare its score to the matrix during the match, and show the winner and statistics at seven points.
4. **UART** — During a rally, interrupt the handheld’s tilt link. Show the frozen game, reconnect, and resume from the same position.

## Sources for the poster

- **Proton and RP2350.** Board rails and header labels, GPIO function selection, PIO shifting and coordination between cores. [Purdue Proton guide](https://ece362-purdue.github.io/proton-labs/) · [Proton header diagram](https://ece362-purdue.github.io/proton-labs/assets/Proton%20Pinout%20Diagram.pdf) · [RP2350 datasheet](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf) · [SDK 2.2 GPIO definitions](https://github.com/raspberrypi/pico-sdk/blob/2.2.0/src/rp2350/hardware_regs/include/hardware/regs/io_bank0.h) · [Pico SDK synchronization](https://www.raspberrypi.com/documentation/pico-sdk/high_level.html#pico_sync)
- **Matrix and level shifting.** Panel size and power, HUB75 input orientation, buffered signals, and the two-chip wiring option. [Adafruit 2279 panel](https://www.adafruit.com/product/2279) · [HUB75 connections](https://learn.adafruit.com/32x16-32x32-rgb-led-matrix/new-wiring) · [Adafruit buffered interface](https://learn.adafruit.com/adafruit-triple-led-matrix-bonnet-for-raspberry-pi-with-hub75/pinouts) · [TI SN74AHCT245 datasheet, pinout and function table](https://www.ti.com/lit/ds/symlink/sn74ahct245.pdf)
- **Tilt.** Bosch sections 3.3, 3.6.5.4 and 4.3 cover fusion mode, Euler roll and registers. The breakout guide identifies the pins and address. [Bosch BNO055 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bno055-ds000.pdf) · [Adafruit BNO055 pinout](https://learn.adafruit.com/adafruit-bno055-absolute-orientation-sensor/pinouts) · [Pico SDK I2C transfers](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html#hardware_i2c)
- **Vibration.** ERM open-loop setup, waveform library A, motor outputs and motor type. [TI DRV2605L datasheet](https://www.ti.com/lit/ds/symlink/drv2605l.pdf) · [Adafruit driver pinout](https://learn.adafruit.com/adafruit-drv2605-haptic-controller-breakout/pinouts) · [Adafruit 1201 motor](https://www.adafruit.com/product/1201)
- **TFT and card socket.** Purdue’s wiring diagram identifies both headers. The LCD example’s LCD_Init and LCD_direction functions supply the ILI9341 setup and landscape settings. [MSP2202 guide](https://github.com/ece362-purdue/proton-labs/blob/main/project-lcd/README.md) · [Wiring diagram](https://raw.githubusercontent.com/ece362-purdue/proton-labs/main/project-lcd/images/wiring.png) · [Purdue example archive](https://raw.githubusercontent.com/ece362-purdue/proton-labs/main/project-lcd/lcd.zip)
- **microSD protocol.** Part 1, Physical Layer Simplified Specification, chapter 7 covers SPI commands, addressing and response tokens. [SD Association specifications](https://www.sdcard.org/downloads/pls/)

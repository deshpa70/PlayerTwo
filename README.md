# Player Two | Team handoff

Two handheld Protons each read a tilt sensor and drive a vibration motor. The console Proton receives both tilt angles, runs Pong, draws the court on the RGB matrix, and shows the menu and statistics on the TFT. The console cable port determines which player is red (P1, left) or cyan (P2, right).

**Ready for the bench.** Both game images and the matrix diagnostic built for the Proton RP2350B. In host tests, each player won a 7–6 match, the TFT updated, and the console saved and reloaded the correct totals. All physical checks are still open. For assembly and signoff, use the companion **Player Two | Wiring and bench checks** (`docs/wiring.md` in the repository).

## Where to work and what changed

| Area | Files | Changes the team should know |
|---|---|---|
| Board and pins · steps 1–2 | `common/proton.h`, `console/pins.h`, both CMake projects | Both builds target the RP2350B with 16 MB flash. Console TFT and SD use separate SPI ports. Startup levels and the shared hit-effect name were corrected. |
| RGB matrix · step 3 | `console/hub75.c`, `hub75.h`, `hub75.pio`, `matrix_scan.c` | PIO clocks 64 columns per row pair. Core 1 switches display buffers between full scans. The diagnostic checks colors, row order and motion. |
| Handhelds · steps 4, 5, 8 | `controller/main.c`, `common/protocol.h` | Both handhelds run one image. Each sends a signed roll angle only after a successful read. A paddle return sends one click to the handheld that hit the ball. The driver checks I2C writes and retries setup on a later command if needed. |
| Match and links · steps 5–7 | `console/main.c` | Fixed hits after the ball had passed a paddle. First to seven wins. Losing either tilt stream freezes the match. Both streams must recover before play resumes. |
| TFT · step 9 | `console/ili9341.c`, `ili9341.h`, UI in `console/main.c` | Replaced the ST7735 setup with Purdue’s setup for the kit’s MSP2202. The 320 × 240 display shows the menu, live score, pause status and results. |
| SD and integration · steps 10–11 | `console/sd_stats.c`, `sd_stats.h`, match-end code in `console/main.c` | Games, wins per player, best rally and total hits persist on a dedicated card. Failed saves leave the game playable and show **STATS IN RAM ONLY**. Two simulated matches exercised game logic, TFT and storage together. |

## Build and flash

With the debug probe attached to the board being programmed, PlatformIO can upload either game image.

```sh
platformio run -e proton --target upload
platformio run -e console --target upload
```

Use `proton` for each handheld and `console` for the game console.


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
| Both handhelds | `controller/build/player_two_controller.uf2` |

## What to show at checkoff

1. **PIO** — On the matrix, show two independently moving paddles, the ball, and a point awarded to the opponent after a miss.
2. **I2C** — Tilt one controller at a time. Return the ball once on each side so both players can feel their own paddle-hit click.
3. **SPI** — Show the TFT menu before play, compare its score to the matrix during the match, and show the winner and statistics at seven points.
4. **UART** — During a rally, interrupt each handheld’s tilt link in turn. Show the frozen game, reconnect, and resume from the same position.

For the proposal’s SD feature, reboot after a completed match and show the saved menu totals. Step 10 of the wiring guide includes the card-present and card-absent checks.

## Sources for the poster

- **Proton and RP2350.** Board rails and header labels, GPIO function selection, PIO shifting and coordination between cores. [Purdue Proton guide](https://ece362-purdue.github.io/proton-labs/) · [Proton header diagram](https://ece362-purdue.github.io/proton-labs/assets/Proton%20Pinout%20Diagram.pdf) · [RP2350 datasheet](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf) · [SDK 2.2 GPIO definitions](https://github.com/raspberrypi/pico-sdk/blob/2.2.0/src/rp2350/hardware_regs/include/hardware/regs/io_bank0.h) · [Pico SDK synchronization](https://www.raspberrypi.com/documentation/pico-sdk/high_level.html#pico_sync)
- **Matrix and level shifting.** Panel size and power, HUB75 input orientation, buffered signals, and the two-chip wiring option. [Adafruit 2279 panel](https://www.adafruit.com/product/2279) · [HUB75 connections](https://learn.adafruit.com/32x16-32x32-rgb-led-matrix/new-wiring) · [Adafruit buffered interface](https://learn.adafruit.com/adafruit-triple-led-matrix-bonnet-for-raspberry-pi-with-hub75/pinouts) · [TI SN74AHCT245 datasheet, pinout and function table](https://www.ti.com/lit/ds/symlink/sn74ahct245.pdf)
- **Tilt.** Bosch sections 3.3, 3.6.5.4 and 4.3 cover fusion mode, Euler roll and registers. The breakout guide identifies the pins and address. [Bosch BNO055 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bno055-ds000.pdf) · [Adafruit BNO055 pinout](https://learn.adafruit.com/adafruit-bno055-absolute-orientation-sensor/pinouts) · [Pico SDK I2C transfers](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html#hardware_i2c)
- **Vibration.** ERM open-loop setup, waveform library A, effect 1, motor outputs and motor type. [TI DRV2605L datasheet](https://www.ti.com/lit/ds/symlink/drv2605l.pdf) · [Adafruit driver pinout](https://learn.adafruit.com/adafruit-drv2605-haptic-controller-breakout/pinouts) · [Adafruit 1201 motor](https://www.adafruit.com/product/1201)
- **TFT and card socket.** Purdue’s wiring diagram identifies both headers. The LCD example’s LCD_Init and LCD_direction functions supply the ILI9341 setup and landscape settings. [MSP2202 guide](https://github.com/ece362-purdue/proton-labs/blob/main/project-lcd/README.md) · [Wiring diagram](https://raw.githubusercontent.com/ece362-purdue/proton-labs/main/project-lcd/images/wiring.png) · [Purdue example archive](https://raw.githubusercontent.com/ece362-purdue/proton-labs/main/project-lcd/lcd.zip)
- **microSD protocol.** Part 1, Physical Layer Simplified Specification, chapter 7 covers SPI commands, addressing and response tokens. [SD Association specifications](https://www.sdcard.org/downloads/pls/)

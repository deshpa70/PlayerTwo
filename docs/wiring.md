# Player Two | Wiring and bench checks

## Controller-only terminal tests

Build with `pio run -e controller_bench` and flash
`.pio/build/controller_bench/firmware.uf2`. With CMake, build the
`controller_bench` target and flash `controller_bench.uf2`.
Open the controller's USB serial port with `pio device monitor -e controller_bench`.
The menu offers **1 Wiring**, **2 I2C and tilt**, **3 Rumble**, and **4 UART**.
Use the normal controller image again when reconnecting to the game.

Start with the wiring check. With USB and the console disconnected, check
ground continuity, SDA/SCL routing, and shorts with a meter. Check the 3.3 V
rail and polarity before attaching the breakouts. With power off, add a
GP8-to-GP9 jumper for the optional UART loopback. Remove it before reconnecting
the console. The loopback checks the handheld pins and framing. Use steps
5–8 below for console wiring, player identity, disconnect recovery and rumble
commands from the game.

For negative checks, disconnect power before each change. Disconnect the
BNO055 and expect option 2 to fail. Disconnect the DRV2605L and expect option
3 to fail. Remove the UART jumper and expect option 4 to fail. Restore each
connection and rerun its test. Option 3 confirms the driver accepted the
command. Feel the motor pulse to verify its output wiring.

Build one subsystem at a time. Steps 1–11 follow the firmware milestones. Each **Pass** describes something you can see, measure or feel. Mark a step complete after you observe it on the hardware. A working paddle confirms tilt data reaches the console. The paddle-hit test separately checks the return wire to the motor driver.

## 1. Identify the boards and firmware

Label the Protons **Console**, **P1** and **P2**. Use the GP numbers printed on the board. Identify 3V3 and GND before placing any jumper. [Purdue Proton header diagram](https://ece362-purdue.github.io/proton-labs/assets/Proton%20Pinout%20Diagram.pdf)

Gather the 64 × 32 HUB75 panel and its power lead, regulated 5 V supply rated for at least 4 A, two 20-pin SN74AHCT245 buffers or a compatible buffered adapter, MSP2202 TFT, dedicated microSD card, two BNO055 breakouts, two DRV2605L breakouts, two mini disc motors, USB leads and jumper wires. For the two-chip build, gather one 0.1 µF capacitor per buffer. The TFT needs 0.1 µF and 10 µF capacitors and the SD connection needs a 10 kΩ resistor.

Flash one board at a time using the lab’s UF2 procedure. In USB boot mode, copy the indicated UF2 to the board’s mounted drive and let it reboot.

| Board | First image | When to change it |
|---|---|---|
| Console | console/build/matrix_scan.uf2 | After step 3, flash console/build/player_two_console.uf2. |
| P1 and P2 | controller/build/player_two_controller.uf2 | Use this same image throughout. The console port selects the player. |

**Pass.** The correct image copied to each labeled board and it rebooted. The first visible proof of the console image is the test pattern in step 3.

## 2. Set up power and ground

1. Disconnect USB and switch off the panel supply before adding wires. Power each Proton from its own USB connection. Its local 3V3 rail supplies the handheld breakouts or the TFT.
2. Run the panel supply’s +5 V and return directly to the panel’s marked power connector using its power lead. Take buffer power from that 5 V supply. Keep panel current off the breadboard and Proton headers.
3. Join panel ground, buffer ground and console GND. Connect the HUB75 signal-header GND pins to this common ground. Each player cable will add a ground between its handheld and the console. Keep the three boards’ positive rails separate.

**Pass.** With all power off, a meter shows continuity between the intended ground points. Check polarity at the disconnected panel plug under power and confirm about +5 V. Check about +3.3 V between each Proton’s 3V3 and GND. Power down before inserting connectors. If a reading has the wrong sign or voltage, trace that supply before continuing.

## 3. Wire the matrix and test the scan

Use the panel’s **INPUT** connector. Identify signal labels on the panel or its matching pinout before connecting the ribbon cable. The map assumes a 64 × 32 panel with four row-address lines, A–D, such as Adafruit 2279. [Panel specification](https://www.adafruit.com/product/2279) · [HUB75 connector orientation](https://learn.adafruit.com/32x16-32x32-rgb-led-matrix/new-wiring)

**With two breadboard buffers:** Label the chips U1 and U2. The pin numbers below are for the 20-pin DIP viewed from above, with pin 1 beside the notch or dot. On each chip connect pin 20 (VCC) and pin 1 (DIR) to +5 V. Connect pin 10 (GND) and pin 19 (active-low enable) to ground. Place 0.1 µF between pins 20 and 10 close to each chip. This sends signals from the Proton on side A to the panel on side B. [TI pin diagram and function table](https://www.ti.com/lit/ds/symlink/sn74ahct245.pdf)

| Console GPIO | Buffer input pin → output pin | HUB75 INPUT signal |
|---|---|---|
| GP2 | U1 2 → 18 | R1 |
| GP15 | U1 3 → 17 | G1 |
| GP4 | U1 4 → 16 | B1 |
| GP5 | U1 5 → 15 | R2 |
| GP6 | U1 6 → 14 | G2 |
| GP7 | U1 7 → 13 | B2 |
| GP8 | U1 8 → 12 | CLK |
| GP9 | U1 9 → 11 | A |
| GP10 | U2 2 → 18 | B |
| GP11 | U2 3 → 17 | C |
| GP12 | U2 4 → 16 | D |
| GP13 | U2 5 → 15 | LAT or STB |
| GP14 | U2 6 → 14 | OE |

Tie unused U2 inputs 7, 8 and 9 to ground and leave outputs 13, 12 and 11 open. **Panel OE goes through GP14.** Buffer pin 19 stays grounded on both chips.

**With a buffered adapter:** Use the first and last columns of the table. Route each GP to the adapter’s matching 3.3 V logic input. Follow that adapter’s own power, enable, ground and ribbon-header pinout.

**Pass.** Power up with the matrix test UF2. Facing the panel, expect red upper left, green upper right, blue lower left, yellow lower right and white at center. After two seconds a cyan line should sweep all 64 columns without a break at the middle. If one color is wrong, trace that half’s RGB wires. If rows repeat, trace A–D. If blank, check power, INPUT orientation, both buffer enables and panel OE. With a logic analyzer, look for 64 clock pulses per latch, addresses 0–15, and OE high during the latch. After it passes, flash the console game UF2.

## 4. Wire and test each tilt sensor

Repeat this table on P1 and P2. Use the default BNO055 address 0x28 and mount the sensors in the same orientation. Each handheld has its own I2C bus.

| Handheld Proton | Its BNO055 breakout |
|---|---|
| 3V3 | VIN |
| GND | GND |
| GP4 | SDA |
| GP5 | SCL |

**Pass with a logic analyzer.** Connect analyzer ground to handheld GND and probe GP8 (TX). Decode as UART, 115200 baud, 8 data bits, no parity, one stop bit. Expect a six-byte tilt packet about every 10 ms. Its format is `A5 01 low high seq crc`. At level, the signed little-endian angle should be near zero. At about +30° expect roughly `B8 0B`, and at −30° roughly `48 F4`. If silent, check VIN, GND, SDA/SCL and the sensor address. A controller started with the sensor disconnected should send no tilt packets. Power off before restoring it.

**Without an analyzer**, use the independent paddle checks in steps 5 and 6 to confirm each sensor and its outgoing link together.

## 5. Connect P1 and verify one paddle

Upload the normal controller with `platformio run -e proton --target upload` while the probe is attached to P1. Attach the probe to the console and upload with `platformio run -e console --target upload`. Remove any GP8-to-GP9 loopback jumper from the handheld before connecting the player cable.

Start with P2 disconnected. Each player cable carries three wires. The TX and RX names below are from the board named in that column.

| P1 handheld | Console | Purpose |
|---|---|---|
| GP8 TX | GP29 RX | Tilt to console |
| GP9 RX | GP28 TX | Hit commands to P1 |
| GND | GND | Signal reference |

**Pass.** In the menu, level P1 and check that the red left paddle centers. Roll through roughly −30° and +30° and hold briefly at each end. Red should move to the top and bottom. Cyan and the white ball should remain centered. If red stays still, trace P1 GP8 to console GP29 and verify ground. Test the return wire in step 8.

## 6. Connect P2 and play a match

| P2 handheld | Console | Purpose |
|---|---|---|
| GP8 TX | GP37 RX | Tilt to console |
| GP9 RX | GP36 TX | Hit commands to P2 |
| GND | GND | Signal reference |

**Pass.** Move P2 alone and confirm only the cyan right paddle moves. Move P1 alone and confirm only red moves. Hold both controllers past 40° in either direction for about one second, then release. Play from 0–0. Return the ball on each side and let each player score. A miss on the left awards cyan a point. A miss on the right awards red a point. First to seven wins. After two seconds, repeat the hold to return to the menu, release, then repeat to start at 0–0. If the colors follow the wrong hands, check the labels on the two console ports.

## 7. Interrupt each tilt link

During a rally, leave all boards powered and lift only P1’s tilt-signal wire at console GP29. Keep ground connected. Restore it, then repeat at GP37 for P2.

**Pass.** After about 250 ms the matrix shows pause bars. Moving the other handheld leaves the paddles, ball and score frozen. After reconnection, both tilt streams must be healthy for one second, followed by about half a second before the ball moves from its saved position. Interrupt both links and restore only one. The game should stay paused until both recover. If a single break fails to pause play, confirm you interrupted the handheld TX line.

## 8. Add both haptic drivers and motors

With power off, add one driver and motor to each handheld. Keep the BNO055 connected. The DRV2605L shares SDA and SCL with that sensor and uses address 0x5A.

| Handheld connection | Its DRV2605L breakout |
|---|---|
| 3V3 and GND | VIN and GND respectively |
| GP4 and GP5 | SDA and SCL respectively |
| Motor positive and negative leads | Motor + and motor − respectively |

**Pass.** Each handheld should click once on startup. Start a rally. A red paddle return should click P1 once, and a cyan return should click P2 once. Neither should click on a wall bounce. Scoring and match end have separate effects. If there is no startup click, trace the local driver and motor. If startup works and a paddle return is silent, trace console GP28 → P1 GP9 or console GP36 → P2 GP9.

## 9. Connect the TFT display header

Use the MSP2202’s nine-pin **display** header. Connect the two capacitors in parallel across VCC and GND close to the module. If the 10 µF capacitor is polarized, connect its positive lead to 3V3. [Purdue wiring diagram](https://raw.githubusercontent.com/ece362-purdue/proton-labs/main/project-lcd/images/wiring.png)

| Display pin and label | Console connection |
|---|---|
| 1 VCC | 3V3 |
| 2 GND | GND |
| 3 CS | GP17 |
| 4 nRESET | GP16 |
| 5 DC | GP20 |
| 6 SDI / MOSI | GP19 |
| 7 SCK | GP18 |
| 8 LED | 3V3 |
| 9 SDO / MISO | Leave open |

**Pass.** Boot with handheld links disconnected. The landscape menu should read PLAYER TWO, with red P1 and cyan P2 shown disconnected. Connect both and watch each become READY. Start a match, compare both displays’ scores, and check HITS increases on a return. RALLY resets on the next serve. Interrupt a tilt link and confirm the TFT names the missing player. Play to seven and check the winner, score and best rally. If the backlight glows but no text appears, trace reset, DC, CS, MOSI and SCK on this header.

## 10. Connect the card header and verify retention

Use the separate five-pin **SD** header on the same module. Power comes through the TFT header. Connect a 10 kΩ resistor from SD_MISO to 3V3. With power off, insert a dedicated microSD card you can overwrite. The firmware writes a raw 512-byte record at sector 1000.

| SD pin and label | Console connection |
|---|---|
| 1 SD_CS | GP41 |
| 2 SD_MOSI | GP43 |
| 3 SD_MISO | GP40 and the 10 kΩ pull-up |
| 4 SD_CLK | GP42 |
| 5 FLASH_CS | Leave open |

**Pass.** Note games, wins and best rally on the menu. Complete a match with a paddle return, then reboot with the same card inserted. Games and the winner’s wins should each increase by one. Best rally should retain the larger of the previous record and this match’s best. If the TFT works but totals disappear, check the dedicated card, the SD header, chip select and MISO pull-up.

**Card-absent check.** Power down, remove the card, reboot and complete a match. The results screen should show **STATS IN RAM ONLY**. Power down, reinsert the original card and reboot. Its previous saved totals should return.

## 11. Record the final three-board checkoff

Run one match with everything attached. Record initials and date only after observing each result. The SD reboot check covers the additional proposal feature.

| Check | Pass condition | Initials / date |
|---|---|---|
| SPI TFT | Both READY before play. Live score agrees with the matrix. Winner and stats appear at seven. | |
| PIO matrix | Two paddles move independently, the ball crosses the court and a miss changes the score. | |
| I2C tilt and haptics | Each tilt moves its own paddle. Each paddle return clicks only its own handheld. | |
| UART pause | Interrupt P1 and P2 separately. Each interruption freezes play and each reconnection restores it. | |
| SD persistence | Reboot with the card. Games, wins and best rally match the expected totals. | |

# Player Two - firmware skeleton

    common/protocol.h   shared 6-byte UART frame (CRC8, resync parser)
    controller/         flash on BOTH controller Protons (BNO055 + DRV2605L + UART)
    console/            flash on the console Proton (PIO HUB75, TFT, SD, game logic)

Build from the project root (Pico SDK 2.2, Proton RP2350B):
    export PICO_SDK_PATH="$HOME/.platformio/packages/framework-picosdk"
    export PICO_TOOLCHAIN_PATH="$HOME/.platformio/packages/toolchain-gccarmnoneeabi"
    cmake -S console -B console/build -G Ninja
    cmake --build console/build
    cmake -S controller -B controller/build -G Ninja
    cmake --build controller/build

The paths above use the lab's PlatformIO installation. Board and flash specifications: [Purdue Proton documentation](https://ece362-purdue.github.io/proton-labs/).

Use the [wiring tables and reference diagrams](docs/wiring.md) for all three Protons.
Start/continue gesture: both players tilt past 40 deg for ~0.8 s.
SD: stats are stored as a raw block (LBA 1000) - use a dedicated card, not one with files on it.

## Team handoff

| Area | Files | Work covered |
|---|---|---|
| Console game and player links | `console/main.c`, `console/pins.h` | Gameplay, UART receive and hit messages, disconnect pause, TFT screens |
| Console displays and storage | `console/hub75.*`, `console/st7735.*`, `console/sd_stats.*` | Matrix refresh, TFT transfers, SD records |
| Both handhelds | `controller/main.c` | Sensor sampling, tilt packets, local motor effects |
| Shared definitions | `common/protocol.h`, `common/proton.h` | Packet layout, effect IDs, and board configuration |

| Step | Change and verification |
|---|---|
| 1. Build | Fixed the hit-effect name. Both images build for the Proton RP2350B with 16 MB flash. |
| 2. Wire | Verified the pin map and separated TFT (SPI0) from SD (SPI1). Fixed startup pin levels and matrix pixel packing. |
| 3. Matrix | Frames now swap between scans. The [matrix bench test](docs/wiring.md#matrix-bench-test) builds and passed a host simulation. Physical panel check pending. |
| 4. Tilt | Only successful roll reads produce tilt packets. Signed angles and failure recovery passed a host simulation. [Handheld bench check](docs/wiring.md#handheld-tilt-bench-test) pending. |
| 5. One paddle | Simulated handheld packets moved only the red paddle in the console menu. [Two-board bench check](docs/wiring.md#one-paddle-bench-test) pending. |
| 6. Match | Fixed late paddle hits. Two simulated matches verified scoring, wins on both sides, and restart. [Three-board bench check](docs/wiring.md#two-player-match-bench-test) pending. |
| 7. Disconnect | Both paddles and the ball freeze on timeout. Each link must recover before play resumes. [Unplug/reconnect test](docs/wiring.md#disconnect-and-resume-bench-test) passed in simulation; bench check pending. |
| 8. Haptics | Each paddle hit sends one click to its handheld. Hit routing and recovery from failed driver transfers passed host tests. [Motor bench check](docs/wiring.md#paddle-hit-vibration-bench-test) pending. |

**Pending bench work.** The kit target is the MSP2202/ILI9341. The current TFT source still initializes an ST7735R; adapting that driver and checking the screen is step 9. The two-controller link, haptics, and SD persistence also await hardware verification.

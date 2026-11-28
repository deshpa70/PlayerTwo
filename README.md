# Player Two - firmware skeleton

    common/protocol.h   shared 6-byte UART frame (CRC8, resync parser)
    controller/         flash on BOTH controller Protons (BNO055 + DRV2605L + UART)
    console/            flash on the console Proton (PIO HUB75, TFT, SD, game logic)

Build (Pico SDK, RP2350):
    cd controller && mkdir build && cd build && cmake .. && make
    cd console    && mkdir build && cd build && cmake .. && make

Need to edit `console/pins.h` and the pin #defines at the top of `controller/main.c` to wiring.
Wiring: controller UART TX -> console RX, controller RX <- console TX, common GND.
Start/continue gesture: both players tilt past 40 deg for ~0.8 s.
SD: stats are stored as a raw block (LBA 1000) - use a dedicated card, not one with files on it.
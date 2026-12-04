# Changelog

## 2026-12-03, main (no deployment)

Moved console HUB75 G1 from GP3 to GP15 in the matrix tests and game.
Move the Proton end of the G1 jumper to GP15 and keep the same buffer channel.

## 2026-12-03, main (no deployment)

Added a standalone GPIO matrix test that cycles solid red, green, and blue.
Build with `pio run -e matrix_gpio_test` and flash the UF2 to the console.

## 2026-12-03, main (no deployment)

Added a separate USB serial controller bench build for wiring, I2C tilt, rumble
and UART loopback checks. See the wiring guide for build and flash commands.

# Changelog

## 2026-12-03, main (no deployment)

Added a standalone GPIO matrix test that cycles solid red, green, and blue.
Build with `pio run -e matrix_gpio_test` and flash the UF2 to the console.

## 2026-12-03, main (no deployment)

Added a separate USB serial controller bench build for wiring, I2C tilt, rumble
and UART loopback checks. See the wiring guide for build and flash commands.

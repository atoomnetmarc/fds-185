![](ESP32-S2/esp32-s2-on-back.jpg)

![](ESP32-S2/esp32-s2-game-of-life.jpg)

# ESP32-S2 mini

The [ESP32-S2](ESP32-S2/) drives the FDS-185 LED matrix without jitter, using I2S LCD parallel mode with DMA. It runs Conway's Game of Life on the 48x80 display and has a web UI for WiFi setup, configuration and firmware updates. See [ESP32-S2/CONTEXT.md](ESP32-S2/CONTEXT.md) for details.

Try it in your browser: <https://atoomnetmarc.github.io/fds-185/>. The demo runs the firmware on an emulated ESP32-S2. See [how it works](ESP32-S2/demo/README.md).

# Atmega328p

[This directory](Atmega328p/) contains some test code that displays patterns on the FDS-185 LED matrix. Surtronic BV made the matrix. I bought some panels second hand from [Baco Army Goods](https://www.baco-army-goods.nl/).

You can find the schematic PDF of a similar LED matrix, the FDS-184, here: https://www.circuitsonline.net/forum/view/message/1487359#1487359
The FDS-185 has more shift registers: 30 instead of 24.

To connect the microcontroller:

1. Desolder the Lattice PLD.
2. Solder wires to chip U1 for the SPI signals.
3. Solder wires to U3 and U6 for the row select signals.

The code runs on an ATMEGA328P. The project is made with Atmel Studio 6.1.

[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)

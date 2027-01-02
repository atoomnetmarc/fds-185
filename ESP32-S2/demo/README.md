# FDS-185 browser demo

This demo runs the ESP32-S2 firmware on an emulated chip in the browser. The page shows the LED matrix with the Game of Life and the serial console. The visitor installs nothing.

`www/demo.css` gives the page the look of [DevicePortal](https://github.com/atoomnetmarc/DevicePortal).

## Build and run

You need PlatformIO and curl. Python 3 serves the site.

```
./build.sh
python3 -m http.server -d dist
```

Open <http://localhost:8000>. The folder `dist` is a static site, so any web server can host it.

## How it works

| File                     | Purpose                                                                   |
| ------------------------ | ------------------------------------------------------------------------- |
| `build.sh`               | Builds the firmware, downloads the emulator and puts the site in `dist`   |
| `www/main.js`            | Connects the page and the emulator                                        |
| `www/emulator-worker.js` | Runs the emulator in a web worker                                         |
| `www/matrix-reader.js`   | Follows the DMA chain of the firmware and decodes the shift register data |
| `www/led-matrix.js`      | Draws the LEDs on a canvas                                                |
| `www/pcb.js`             | Draws the circuit board behind the LEDs                                   |

The emulator is [esp-emu](https://github.com/espressif/esp-emulator) by Espressif (Apache-2.0). The firmware is the same as for the real device.

The demo has no WiFi network. The web UI of the firmware is not reachable.

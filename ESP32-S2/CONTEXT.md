# FDS185 Game of Life Domain Context

## Core Concepts

- **Controller**: An ESP32-S2 (LOLIN S2 Mini) drives a 48x80 LED matrix over I2S LCD parallel mode with DMA.
- **Matrix**: Two 480-byte buffers. `setPixel()` writes the back buffer, `getPixel()` reads the front buffer. I2S LCD DMA streams 16 rows continuously; data, row address, latch and output enable are encoded in each 16-bit word.
- **Game of Life**: Conway's rules run in a dedicated FreeRTOS task every 250 ms. The engine reseeds when the pattern dies, stays stable too long, or reaches the cycle limit. Holding the BOOT button clears the matrix.
- **Runtime Config**: Stored in NVS via the typed `ConfigStore` library, which defines the key names. `NvsKeys.h` holds the NVS namespace. There are no compile-time credentials. A fresh device has an empty WiFi list and no device password; NTP and timezone have built-in code defaults.
- **Device Password**: Stored as a salted SHA-256 hash. The session token is stored in NVS, so a login survives a reboot. A new device password ends all sessions. With no password configured, all web writes are unlocked.
- **Web UI**: An always-on HTTP server on port 80 serves a baked-in ES6+ UI with Status, Display, WiFi, Time, Settings and Firmware tabs. Responses carry a Content-Security-Policy header. Writes require a session cookie unless the config AP is active or no password is configured.
- **Config AP**: A soft-AP started on a long button press or the `portal on` CLI command. It uses WPA2 with a generated password printed to serial and shown on the status page while the AP is active. It runs a captive DNS server and pauses station connecting while active.
- **Firmware Upload**: A raw `.bin` image posted to `/api/ota/upload`. The image magic byte is checked before flashing. A successful upload schedules a reboot. On the next boot the firmware is marked valid to cancel any rollback. Serial flashing uses `esptool`.
- **Serial CLI**: A command-line interface over USB-CDC Serial. Commands are registered from one place through `GameOfLifeApplication::registerSerialCliCommands()`. The `help` command lists the live command table.
- **Diagnostics**: ESP-IDF logging with tags and levels, a `tasks` command for per-task CPU usage and stack watermarks, `stack` for stack high-water marks and base addresses, `web` with TCP listener state, `mem` for internal and PSRAM heap, `dma` for I2S state, and a 5-second task watchdog that monitors the loop task.
- **Memory Layout**: The I2S DMA word stream stays in internal RAM because ESP-IDF does not support DMA to or from PSRAM on the ESP32-S2. AsyncTCP uses a 4 KB task stack. The WiFi and Game of Life task stacks are allocated in PSRAM with `xTaskCreateWithCaps()`; their TCBs stay internal.
- **Build Descriptor**: `BuildInfo.h` embeds git SHA, dirty flag, environment, build date and host. `PRODUCT_VERSION` comes from `version.ini`. `info` and `/api/device` show the version and the build descriptor without the host. The status page shows the version.
- **Native Build**: A native PlatformIO environment compiles and runs host-side tests for the pure geometry, JSON escape and configuration codecs.
- **Matrix Simulator**: `tools/matrix_sim.py` compares the bitbang and I2S LCD word streams and prints their timing. It documents the row-offset and OE-duty-cycle checks.
- **Browser Demo**: `demo/` runs the release firmware on an emulated ESP32-S2 in the browser. It decodes the LED matrix from the DMA word stream, so a change of the word layout in `MatrixDisplay.h` also needs a change in `demo/www/matrix-reader.js`.

## Modules

- **GameOfLifeApplication**: Composition root - owns the global service instances and wires the lifecycle. This is the only place globals live. Namespace `app`.
- **MatrixDisplay**: Owns the two matrix buffers, builds the I2S LCD DMA word stream and maps the row-select signals. Namespace `hardware`.
- **I2sParallelDma**: Configures I2S0 LCD parallel mode and a circular DMA descriptor chain. Namespace `hardware`.
- **MatrixGeometry**: Pure geometry and bit-count helpers shared with the native tests. Namespace `matrix`.
- **GameOfLife**: Runs the generation loop on a `MatrixDisplay`. Namespace `game`.
- **ButtonService**: Poll-based long-press detector on the BOOT button (GPIO 0). Namespace `hardware`.
- **ConfigStore**: Pinned external library with a local adapter - the only access to all runtime configuration. The library has a typed interface and hides NVS persistence. The adapter (`services/ConfigStore.h`) opens the storage, applies the defaults, hashes the device password with a salt and registers the `config` command. Namespace `config`.
- **WiFiService**: WiFi station manager with a connection state machine. A dedicated task tries each configured network in order with a connect timeout. Arduino auto-reconnect is disabled. Starts the mDNS responder and resynchronizes NTP on station connect. Namespace `wifi`.
- **WebServerService**: Always-on HTTP server with an on-demand WPA2 config AP and captive DNS. Serves the baked-in web UI and SSE state stream. Namespace `config`.
- **WebApiHandlers**: REST route registration. Read routes are always available; write routes require an unlocked session. Namespace `config`.
- **WebConfigCodec**: ArduinoJson-based serialization and parsing for WiFi networks and time settings. Namespace `config`.
- **JsonEscape**: Pure C++ JSON string escaping shared by the web API and the native tests. Namespace `config`.
- **AppEvent**: POD events passed through a FreeRTOS queue from the web layer to the composition root. Namespace `app`.
- **WebSession**: Cookie-based session guard. Verifies the salted password hash and replaces the persisted token when the web UI generates a password. Namespace `config`.
- **WebOta**: Streams an uploaded firmware image into the OTA partition and schedules the reboot. Namespace `config`.
- **FreeRTOSDebug**: Per-task CPU usage and stack watermarks. Namespace `freertos_debug`.
- **SerialCli**: Pinned external library. Pure command-line parser with push-driven `feed(char)`, an output callback, runtime command registration with auto-generated help, and zero heap allocation. Namespace `cli`.

## Hardware Pins

| Pin | Function                                                |
| --- | ------------------------------------------------------- |
| 0   | `BTN_CONFIG` - BOOT button, long press starts config AP |
| 2   | `LED_PCB` - onboard LED (config AP active)              |
| 3   | `OE` - shift-register output enable                     |
| 7   | `SPI_SCK` - I2S LCD shift clock                         |
| 11  | `SPI_MOSI` - I2S LCD serial data                        |
| 16  | `STROBE` - shift-register latch                         |
| 18  | `RSU6CS` - row select upper bank                        |
| 33  | `RSU3CS` - row select lower bank                        |
| 35  | `RSC` - row address bit C                               |
| 37  | `RSB` - row address bit B                               |
| 39  | `RSA` - row address bit A                               |

## Communication Patterns

| Pattern              | Mechanism                                                               | Used For                                  |
| -------------------- | ----------------------------------------------------------------------- | ----------------------------------------- |
| **Composition Root** | `GameOfLifeApplication` owns all global instances                       | Service lifetime                          |
| **Startup Order**    | ConfigStore -> Matrix -> Game -> WiFi -> Web -> Button                  | LwIP ready before the HTTP server listens |
| **Config Mode**      | Button long-press or `portal on` -> `WebServerService::startConfigAp()` | Starting the config AP                    |
| **Session**          | `HttpOnly` cookie with a persisted random token                         | Authorizing writes                        |
| **App Events**       | FreeRTOS queue -> `GameOfLifeApplication::loop()`                       | Portal stop and credential reload         |
| **SSE**              | `AsyncEventSource` on `/api/stream`                                     | Live device state                         |
| **Serial CLI**       | Polled in `loop()`; one central registration function                   | Diagnostics and config                    |

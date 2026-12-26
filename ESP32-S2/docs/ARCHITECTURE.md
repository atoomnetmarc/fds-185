# Architecture

## System Map

```
setup() -> GameOfLifeApplication::begin()
loop()  -> GameOfLifeApplication::loop()
```

`GameOfLifeApplication` is the composition root. It owns every service instance and wires the lifecycle. `main.cpp` contains no logic.

## Startup Order

1. The OTA image is marked valid to cancel any rollback.
2. `ConfigStore::begin()` loads the NVS values. `applyDefaults()` fills in a missing hostname and time configuration.
3. `MatrixDisplay::begin()` configures I2S LCD DMA, builds the word stream and starts the scan. The 1 kHz timer remains a diagnostic heartbeat.
4. `GameOfLife::begin()` seeds the back buffer and starts the generation task.
5. `WiFiService::begin()` starts the station state machine and mDNS responder.
6. `WebServerService::begin()` registers routes and starts the HTTP server on port 80. AsyncTCP runs with a 4 KB task stack. The WiFi and Game of Life task stacks are allocated in PSRAM; their TCBs stay internal.
7. `ButtonService::begin()` configures the BOOT button.
8. Time configuration is applied with `configTzTime()`.
9. Serial CLI commands are registered from one place.
10. The loop task is added to the 5-second task watchdog.

A failed `begin()` of the config store, matrix, game, WiFi or web server is logged and stops startup.

## Data Flow

- **Display**: I2S LCD DMA streams a circular word buffer for all 16 rows. Each row has 240 data words, 4 latch words and 600 display words. The row address, latch and output enable are encoded in the same words. `swapBuffers()` rebuilds the stream from the new front buffer.
- **Game**: Every 250 ms the engine counts live cells in both buffers, handles dead/stable states, swaps the buffers and computes the next generation into the new back buffer.
- **Config writes**: The web API validates JSON with ArduinoJson, and writes NVS through `ConfigStore`. After a WiFi change it posts `AppEvent`s to the queue. The composition root consumes the events, stops the config AP and reloads WiFi. A time change takes effect at the next WiFi connection or reboot.
- **Config AP**: A long press or `portal on` starts the WPA2 soft-AP and captive DNS. The application loop detects the AP state change and pauses the WiFi station task.
- **Firmware upload**: A raw `.bin` is streamed into the OTA partition by `WebOta`. The first byte must be 0xE9. A successful upload schedules a reboot; the next boot marks the image valid.

## Module Structure

```
include/
├── config.h                      # Pin map
├── gameoflife.h                  # Game of Life engine
├── app/GameOfLifeApplication.h   # Composition root
├── hardware/
│   ├── ButtonService.h
│   ├── I2sParallelDma.h
│   ├── MatrixDisplay.h
│   └── MatrixGeometry.h
├── services/
│   ├── AppEvent.h
│   ├── ConfigStore.h
│   ├── ConfigTypes.h
│   ├── JsonEscape.h
│   ├── NvsKeys.h
│   ├── WebApiHandlers.h
│   ├── WebConfigCodec.h
│   ├── WebOta.h
│   ├── WebServerService.h
│   ├── WebSession.h
│   └── WiFiService.h
└── utils/FreeRTOSDebug.h

src/                              # Mirrors include/
├── main.cpp
├── SerialCliCommands.cpp         # Application-specific CLI commands
├── gameoflife.cpp
├── app/
├── hardware/
├── native/                       # Host-side tests
├── services/
└── utils/

webui/                            # Baked into WebContent.h at build time
tools/                            # Version, build info, web UI and firmware tools
.github/workflows/                # CI build and tests
```

## Communication Patterns

| Pattern              | Mechanism                                          | Used For                          |
| -------------------- | -------------------------------------------------- | --------------------------------- |
| **Composition Root** | `GameOfLifeApplication` owns all instances         | Service lifetime                  |
| **App Events**       | FreeRTOS queue                                     | Portal stop and credential reload |
| **SSE**              | `AsyncEventSource` on `/api/stream`                | Live device state                 |
| **Session**          | `HttpOnly` cookie with a persisted token           | Authorizing writes                |
| **Serial CLI**       | Polled in `loop()`                                 | Diagnostics and config            |
| **Logging**          | ESP-IDF logging with tags                          | Service diagnostics               |
| **Diagnostics**      | `web`, `mem`, `tasks`, `stack`, `dma` CLI commands | Memory, TCP, stack and I2S state  |

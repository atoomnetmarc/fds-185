/**
 * @file SerialCliCommands.cpp
 * @brief Application-specific serial CLI commands.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "app/GameOfLifeApplication.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "BuildInfo.h"

namespace app {

    void GameOfLifeApplication::registerSerialCliCommands() {
        registerSystemCommands();
        config::registerConfigCommands(serialCli, configStore);
        config::registerDeviceConfigCommands(serialCli, configStore);
        wifiService.registerCommands(serialCli);
        webServerService.registerCommands(serialCli);

        auto cmdMatrix = [this](int argc, char **argv) {
            (void)argc;
            (void)argv;
            if (matrixStarted) {
                Serial.println(F("matrix: already started"));
                return;
            }
            Serial.println(F("matrix: starting"));
            matrixStarted = display.begin();
            Serial.printf("matrix: %s\r\n", matrixStarted ? "started" : "start failed");
        };
        serialCli.registerCommand({"matrix", cmdMatrix, "Start the LED matrix driver"});

        auto cmdGame = [this](int argc, char **argv) {
            const char *sub = argc >= 2 ? argv[1] : "";
            if (strcmp(sub, "stop") == 0) {
                game.stop();
                gameStarted = false;
                Serial.println(F("game: stopped"));
                return;
            }
            if (gameStarted) {
                Serial.println(F("game: already started"));
                return;
            }
            Serial.println(F("game: starting"));
            gameStarted = game.begin();
            Serial.printf("game: %s\r\n", gameStarted ? "started" : "start failed");
        };
        serialCli.registerCommand({"game", cmdGame, "Start/stop the Game of Life engine"});

        auto cmdPixel = [this](int argc, char **argv) {
            if (argc < 4) {
                Serial.println(F("usage: pixel <x> <y> <on|off>"));
                return;
            }
            const int x = atoi(argv[1]);
            const int y = atoi(argv[2]);
            const bool on = strcmp(argv[3], "on") == 0;
            display.setPixelImmediate(static_cast<int8_t>(x), static_cast<int8_t>(y), on);
            Serial.printf("pixel (%d,%d): %s\r\n", x, y, on ? "on" : "off");
        };
        serialCli.registerCommand({"pixel", cmdPixel, "Set one pixel: pixel <x> <y> <on|off>"});

        auto cmdTicks = [this](int argc, char **argv) {
            if (argc >= 2) {
                display.setAlarmTicks(strtoul(argv[1], nullptr, 10));
                Serial.printf("matrix alarm: %s\r\n", argv[1]);
                return;
            }
            Serial.printf("matrix ticks: %lu, timer freq: %lu\r\n",
                          static_cast<unsigned long>(display.getTickCount()),
                          static_cast<unsigned long>(display.getTimerFrequency()));
        };
        serialCli.registerCommand({"ticks", cmdTicks, "Matrix tick count; 'ticks <alarm>' sets alarm"});

        auto cmdDma = [this](int argc, char **argv) {
            (void)argc;
            (void)argv;
            display.dumpDmaStatus();
        };
        serialCli.registerCommand({"dma", cmdDma, "I2S LCD DMA status"});

        auto cmdInfo = [](int argc, char **argv) {
            (void)argc;
            (void)argv;
            Serial.printf("version: %s\r\n", PRODUCT_VERSION);
            Serial.printf("git:     %s%s\r\n", FW_GIT_SHA, FW_DIRTY ? " (dirty)" : "");
            Serial.printf("env:     %s\r\n", FW_ENV_NAME);
            Serial.printf("build:   %s\r\n", FW_BUILD_DATE);
        };
        serialCli.registerCommand({"info", cmdInfo, "Firmware version and build info"});

        auto cmdPortal = [this](int argc, char **argv) {
            const char *sub = argc >= 2 ? argv[1] : "";
            if (strcmp(sub, "on") == 0) {
                startConfigAp();
                Serial.printf("portal: %s\r\n",
                              webServerService.isApActive() ? "running" : "start failed");
                return;
            }
            if (strcmp(sub, "off") == 0) {
                webServerService.stopConfigAp();
                Serial.println(F("portal: stopped"));
                return;
            }
            Serial.printf("portal: %s\r\n",
                          webServerService.isApActive() ? "running" : "stopped");
            Serial.println(F("usage: portal on|off"));
        };
        serialCli.registerCommand({"portal", cmdPortal, "Start/stop the config portal"});
    }

} // namespace app

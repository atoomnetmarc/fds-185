/**
 * @file GameOfLifeApplication.cpp
 * @brief Composition root - wiring and lifecycle.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "app/GameOfLifeApplication.h"

#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "BuildInfo.h"
#include "config.h"
#include "utils/FreeRTOSDebug.h"

namespace app {

    namespace {
        constexpr const char *TAG = "App";
    } // namespace

    GameOfLifeApplication *GameOfLifeApplication::instance = nullptr;

    GameOfLifeApplication::GameOfLifeApplication()
        : configStore(),
          appEventQueue(xQueueCreate(8, sizeof(app::AppEvent))),
          display(),
          game(display),
          webServerService(configStore, appEventQueue),
          buttonService(BTN_CONFIG, 2000, [this]() { startConfigAp(); }),
          wifiService(configStore),
          serialCli([](const char *data, size_t len) {
              Serial.write(reinterpret_cast<const uint8_t *>(data), len);
          },
                    "FDS185 Game of Life - Serial Commands"),
          lastApActive(false), matrixStarted(false), gameStarted(false) {
        instance = this;
        webServerService.setClearMatrixCallback(&clearMatrixCallback);
        webServerService.setWifiService(wifiService);
    }

    bool GameOfLifeApplication::begin() {
        pinMode(LED_PCB, OUTPUT);
        Serial.begin(115200);
        delay(200);

        esp_ota_mark_app_valid_cancel_rollback();

        ESP_LOGI(TAG, "Config store");
        if (!configStore.begin()) {
            ESP_LOGE(TAG, "Config store failed");
            return false;
        }

#ifdef DISABLE_MATRIX_AUTOSTART
        ESP_LOGW(TAG, "Matrix autostart disabled - use 'matrix start' and 'game start'");
#else
        ESP_LOGI(TAG, "Matrix display");
        if (!display.begin()) {
            ESP_LOGE(TAG, "Matrix display failed");
            return false;
        }
        matrixStarted = true;

        ESP_LOGI(TAG, "Game of life");
        if (!game.begin()) {
            ESP_LOGE(TAG, "Game of life failed");
            return false;
        }
        gameStarted = true;
#endif

        ESP_LOGI(TAG, "WiFi service");
        if (!wifiService.begin()) {
            ESP_LOGE(TAG, "WiFi service failed");
            return false;
        }

        ESP_LOGI(TAG, "Web server");
        if (!webServerService.begin()) {
            ESP_LOGE(TAG, "Web server failed");
            return false;
        }

        ESP_LOGI(TAG, "Button service");
        buttonService.begin();

        ESP_LOGI(TAG, "Time config");
        applyTimeConfig();

        ESP_LOGI(TAG, "Serial CLI");
        registerSerialCliCommands();

        ESP_LOGI(TAG, "Boot done - %s (%s)", PRODUCT_VERSION, FW_GIT_SHA);
        return true;
    }

    void GameOfLifeApplication::loop() {
        esp_task_wdt_reset();

        buttonService.update();
        webServerService.loop();

        // Holding the BOOT button clears the matrix, as in the original firmware.
        if (digitalRead(BTN_CONFIG) == LOW) {
            game.clear();
        }

        const bool apNow = webServerService.isApActive();
        if (apNow != lastApActive) {
            lastApActive = apNow;
            if (apNow) {
                wifiService.pause();
            } else {
                wifiService.resume();
            }
        }

        AppEvent event;
        while (xQueueReceive(appEventQueue, &event, 0) == pdTRUE) {
            switch (event.type) {
                case AppEventType::AP_STOP_REQUESTED:
                    webServerService.stopConfigAp();
                    wifiService.resume();
                    wifiService.request(wifi::Reason::CREDENTIALS_UPDATED);
                    break;
                case AppEventType::CREDENTIALS_UPDATED:
                    wifiService.request(wifi::Reason::CREDENTIALS_UPDATED);
                    break;
            }
        }

        while (Serial.available()) {
            serialCli.feed(static_cast<char>(Serial.read()));
        }
    }

    void GameOfLifeApplication::startConfigAp() {
        if (webServerService.isApActive()) {
            return;
        }
        ESP_LOGI(TAG, "Starting config AP");
        webServerService.startConfigAp();
    }

    void GameOfLifeApplication::applyTimeConfig() {
        const config::TimeConfig &timeCfg = configStore.getTimeConfig();
        setenv("TZ", timeCfg.timezone, 1);
        tzset();

        const char *ntpServers[config::CFG_MAX_NTP_SERVERS] = {};
        size_t ntpCount = 0;
        for (size_t i = 0; i < config::CFG_MAX_NTP_SERVERS; i++) {
            if (timeCfg.ntpServer[i][0] != '\0') {
                ntpServers[ntpCount++] = timeCfg.ntpServer[i];
            }
        }
        configTzTime(timeCfg.timezone, ntpServers[0], ntpServers[1], ntpServers[2]);
    }

    void GameOfLifeApplication::clearMatrixCallback() {
        if (instance != nullptr) {
            instance->game.clear();
        }
    }

    void GameOfLifeApplication::registerSerialCliCommands() {
        registerSystemCommands();
        configStore.registerCommands(serialCli);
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

    void GameOfLifeApplication::registerSystemCommands() {
        auto cmdState = [](int argc, char **argv) {
            (void)argc;
            (void)argv;
            Serial.printf("version: %s\r\n", PRODUCT_VERSION);
            Serial.printf("uptime:  %lu s\r\n", static_cast<unsigned long>(millis() / 1000));
            Serial.printf("heap:    %lu B free\r\n", static_cast<unsigned long>(ESP.getFreeHeap()));
        };
        serialCli.registerCommand({"state", cmdState, "Firmware version, uptime and heap"});

        auto cmdTasks = [](int argc, char **argv) {
            (void)argc;
            (void)argv;
            float idlePercent = 0.0f;
            const auto tasks = freertos_debug::getCpuUsageTopTasks(32, idlePercent);
            Serial.printf("idle cpu: %.1f%%\r\n", static_cast<double>(idlePercent));
            Serial.println(F("name             state cpu%    prio  stack free"));
            for (const auto &task : tasks) {
                Serial.printf("%-16s %c     %5.1f%% %4u  %6u\r\n", task.task.pcTaskName,
                              freertos_debug::stateToChar(task.task.eCurrentState),
                              static_cast<double>(task.cpuPercent),
                              static_cast<unsigned>(task.task.uxCurrentPriority),
                              static_cast<unsigned>(task.task.usStackHighWaterMark));
            }
        };
        serialCli.registerCommand({"tasks", cmdTasks, "Per-task CPU usage and stack watermarks"});

        auto cmdClear = [](int argc, char **argv) {
            (void)argc;
            (void)argv;
            clearMatrixCallback();
            Serial.println(F("matrix cleared"));
        };
        serialCli.registerCommand({"clear", cmdClear, "Clear the LED matrix"});

        auto cmdReboot = [](int argc, char **argv) {
            if (argc >= 2 && strcmp(argv[1], "yes-really") == 0) {
                Serial.println(F("Rebooting..."));
                delay(200);
                ESP.restart();
                return;
            }
            Serial.println(F("WARNING: this reboots the device."));
            Serial.println(F("Repeat with 'reboot yes-really' to proceed."));
        };
        serialCli.registerCommand({"reboot", cmdReboot, "Trigger reboot (two-step)"});
    }

} // namespace app

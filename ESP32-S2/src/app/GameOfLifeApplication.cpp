/**
 * @file GameOfLifeApplication.cpp
 * @brief Composition root - wiring and lifecycle.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "app/GameOfLifeApplication.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>

#include "BuildInfo.h"
#include "config.h"
#include "utils/FreeRTOSDebug.h"

namespace app {

    namespace {
        constexpr const char *TAG = "App";
    } // namespace

    GameOfLifeApplication *GameOfLifeApplication::instance = nullptr;

    GameOfLifeApplication::GameOfLifeApplication()
        : configStore(config::storage()),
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
        if (!config::openConfigStorage() || !configStore.begin()) {
            ESP_LOGE(TAG, "Config store failed");
            return false;
        }
        config::applyDefaults(configStore);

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
        const config::TimeConfig &timeCfg = configStore.timeConfig();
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

    void GameOfLifeApplication::registerSystemCommands() {
        auto cmdState = [](int argc, char **argv) {
            (void)argc;
            (void)argv;
            Serial.printf("version: %s\r\n", PRODUCT_VERSION);
            Serial.printf("uptime:  %lu s\r\n", static_cast<unsigned long>(millis() / 1000));
            Serial.printf("heap:    %lu B free\r\n", static_cast<unsigned long>(ESP.getFreeHeap()));
        };
        serialCli.registerCommand({"state", cmdState, "Firmware version, uptime and heap"});

        auto cmdMem = [](int argc, char **argv) {
            (void)argc;
            (void)argv;
            multi_heap_info_t internal;
            heap_caps_get_info(&internal, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            multi_heap_info_t psram;
            heap_caps_get_info(&psram, MALLOC_CAP_SPIRAM);
            Serial.printf("heap free:     %u B\r\n",
                          static_cast<unsigned>(internal.total_free_bytes));
            Serial.printf("heap largest:  %u B\r\n",
                          static_cast<unsigned>(internal.largest_free_block));
            Serial.printf("psram free:    %u B\r\n", static_cast<unsigned>(psram.total_free_bytes));
            Serial.printf("psram largest: %u B\r\n",
                          static_cast<unsigned>(psram.largest_free_block));
        };
        serialCli.registerCommand({"mem", cmdMem, "Free heap and PSRAM overview"});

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

        auto cmdStack = [](int argc, char **argv) {
            (void)argc;
            (void)argv;
            const UBaseType_t count = uxTaskGetNumberOfTasks();
            auto *status = new (std::nothrow) TaskStatus_t[count];
            if (status == nullptr) {
                Serial.println(F("stack: allocation failed"));
                return;
            }
            unsigned long totalRuntime = 0;
            const UBaseType_t actual = uxTaskGetSystemState(status, count, &totalRuntime);
            Serial.println(F("name             structHW  apiHW  stackBase"));
            for (UBaseType_t i = 0; i < actual; i++) {
                Serial.printf("%-16s %8u %6u 0x%08x\r\n", status[i].pcTaskName,
                              static_cast<unsigned>(status[i].usStackHighWaterMark),
                              static_cast<unsigned>(uxTaskGetStackHighWaterMark(status[i].xHandle)),
                              static_cast<unsigned>(reinterpret_cast<uintptr_t>(status[i].pxStackBase)));
            }
            delete[] status;
        };
        serialCli.registerCommand({"stack", cmdStack, "Task stack high-water marks and bases"});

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

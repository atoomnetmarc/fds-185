/**
 * @file GameOfLifeApplication.h
 * @brief Composition root - wiring and lifecycle.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "SerialCli.h"
#include "gameoflife.h"
#include "hardware/ButtonService.h"
#include "hardware/MatrixDisplay.h"
#include "services/AppEvent.h"
#include "services/ConfigStore.h"
#include "services/WebServerService.h"
#include "services/WiFiService.h"

namespace app {

    /**
     * @brief Owns all service instances. main.cpp is a thin shell.
     */
    class GameOfLifeApplication {
    public:
        GameOfLifeApplication();

        bool begin();
        void loop();

    private:
        void startConfigAp();
        void applyTimeConfig();
        void registerSerialCliCommands();
        void registerSystemCommands();

        static void clearMatrixCallback();

        config::ConfigStore configStore;
        QueueHandle_t appEventQueue;
        hardware::MatrixDisplay display;
        game::GameOfLife game;
        config::WebServerService webServerService;
        hardware::ButtonService buttonService;
        wifi::WiFiService wifiService;
        cli::SerialCli serialCli;

        bool lastApActive;
        bool matrixStarted;
        bool gameStarted;

        static GameOfLifeApplication *instance;
    };

} // namespace app

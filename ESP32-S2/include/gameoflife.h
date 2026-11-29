/**
 * @file gameoflife.h
 * @brief Conway's Game of Life engine for the LED matrix.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "hardware/MatrixDisplay.h"

namespace game {

    /**
     * @brief Runs the original generation loop on a MatrixDisplay.
     */
    class GameOfLife {
    public:
        explicit GameOfLife(hardware::MatrixDisplay &display);

        bool begin();
        void stop();
        void clear();

        bool isRunning() const {
            return taskHandle != nullptr;
        }

    private:
        static void task(void *param);
        void run();

        hardware::MatrixDisplay &display;
        TaskHandle_t taskHandle;
    };

} // namespace game

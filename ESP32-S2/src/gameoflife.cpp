/**
 * @file gameoflife.cpp
 * @brief Conway's Game of Life engine for the LED matrix.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "gameoflife.h"

#include <esp_heap_caps.h>

#include <cstdlib>

#include "hardware/MatrixGeometry.h"

namespace game {

    namespace {

        uint8_t IRAM_ATTR countNeighbours(hardware::MatrixDisplay &display, int8_t x, int8_t y) {
            uint8_t n = 0;
            n += static_cast<int>(display.getPixel(x - 1, y - 1));
            n += static_cast<int>(display.getPixel(x, y - 1));
            n += static_cast<int>(display.getPixel(x + 1, y - 1));
            n += static_cast<int>(display.getPixel(x - 1, y));
            n += static_cast<int>(display.getPixel(x + 1, y));
            n += static_cast<int>(display.getPixel(x - 1, y + 1));
            n += static_cast<int>(display.getPixel(x, y + 1));
            n += static_cast<int>(display.getPixel(x + 1, y + 1));
            return n;
        }

        void IRAM_ATTR randomize(hardware::MatrixDisplay &display) {
            const int8_t centerX = matrix::WIDTH / 2;
            const int8_t centerY = matrix::HEIGHT / 2;
            const int8_t margin = 4 + esp_random() % 8;

            for (int8_t x = centerX - margin; x < centerX + margin; x++) {
                yield();
                for (int8_t y = centerY - margin; y < centerY + margin; y++) {
                    display.setPixel(x, y, (esp_random() % 2) != 0);
                }
            }
        }

    } // namespace

    GameOfLife::GameOfLife(hardware::MatrixDisplay &display)
        : display(display), taskHandle(nullptr) {}

    void GameOfLife::stop() {
        if (taskHandle != nullptr) {
            vTaskDeleteWithCaps(taskHandle);
            taskHandle = nullptr;
        }
    }

    void GameOfLife::clear() {
        display.clear();
    }

    bool GameOfLife::begin() {
        randomize(display);
        xTaskCreateWithCaps(task, "Game of life", 8192, this, 22, &taskHandle, MALLOC_CAP_SPIRAM);
        return true;
    }

    void GameOfLife::task(void *param) {
        static_cast<GameOfLife *>(param)->run();
    }

    void GameOfLife::run() {
        TickType_t xLastWakeTime = xTaskGetTickCount();
        const TickType_t xTicks = 250 / portTICK_PERIOD_MS;

        uint16_t deadcounter = 0;
        uint16_t stablecounter = 0;
        uint16_t possiblystablecounter = 0;
        uint16_t samecounter = 0;
        uint16_t cyclecounter = 0;

        for (;;) {
            uint16_t matrixNewPixels = 0;
            uint16_t matrixPixels = 0;
            bool sameMatrix = true;

            volatile uint8_t *next = display.nextBuffer();
            volatile uint8_t *current = display.currentBuffer();

            for (uint16_t i = 0; i < matrix::SIZE; i++) {
                yield();
                matrixNewPixels += matrix::countBits(next[i]);
                matrixPixels += matrix::countBits(current[i]);
                if (next[i] != current[i]) {
                    sameMatrix = false;
                }
            }

            if (matrixNewPixels == 0) {
                deadcounter++;
            } else if (sameMatrix) {
                samecounter++;
            } else if (matrixNewPixels == matrixPixels) {
                stablecounter++;
            } else if (abs(static_cast<int>(matrixNewPixels) - static_cast<int>(matrixPixels)) < 5) {
                possiblystablecounter++;
            } else {
                samecounter = possiblystablecounter = stablecounter = deadcounter = 0;
            }

            cyclecounter++;

            if (samecounter > 8 || stablecounter > 40 || possiblystablecounter > 500 ||
                cyclecounter == UINT16_MAX) {
                display.clear();
                cyclecounter = 0;
            }

            if (deadcounter >= 4) {
                randomize(display);
            }

            display.swapBuffers();

            for (int8_t y = 0; y < matrix::HEIGHT; y++) {
                yield();
                for (int8_t x = 0; x < matrix::WIDTH; x++) {
                    const uint8_t neighbours = countNeighbours(display, x, y);
                    switch (neighbours) {
                        case 2:
                            display.setPixel(x, y, display.getPixel(x, y));
                            break;
                        case 3:
                            display.setPixel(x, y, true);
                            break;
                        default:
                            display.setPixel(x, y, false);
                            break;
                    }
                }
            }

            xTaskDelayUntil(&xLastWakeTime, xTicks);
        }
    }

} // namespace game

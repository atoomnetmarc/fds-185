/**
 * @file MatrixDisplay.h
 * @brief Shift-register LED matrix driver with double buffering.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>

#include "hardware/I2sParallelDma.h"
#include "hardware/MatrixGeometry.h"

namespace hardware {

    /**
     * @brief Owns the two matrix buffers and the I2S LCD DMA driver.
     *
     * setPixel() writes the back buffer and getPixel() reads the front buffer.
     * The Game of Life engine swaps the buffers once per generation. The DMA
     * driver scans all rows continuously and carries the control signals in
     * the same word stream.
     */
    class MatrixDisplay {
    public:
        MatrixDisplay();

        bool begin();
        void clear();

        void setPixel(int8_t x, int8_t y, bool color);
        bool getPixel(int8_t x, int8_t y) const;
        void setPixelImmediate(int8_t x, int8_t y, bool color);

        volatile uint8_t *currentBuffer() const {
            return matrix;
        }
        volatile uint8_t *nextBuffer() const {
            return matrixNew;
        }
        void swapBuffers();

        uint32_t getTickCount() const {
            return tickCount;
        }

        uint32_t getTimerFrequency() const {
            return timerGetFrequency(shiftTimerHandle);
        }

        void dumpDmaStatus() const {
            dma.dumpStatus();
        }

        void setAlarmTicks(uint64_t ticks) {
            timerAlarm(shiftTimerHandle, ticks, true, 0);
        }

    private:
        static constexpr uint16_t DATA_WORDS = matrix::SHIFT_ROW_SIZE * 8;
        static constexpr uint16_t LATCH_WORDS = 4;
        static constexpr uint16_t DISPLAY_WORDS = 600;
        static constexpr uint16_t WORDS_PER_ROW = DATA_WORDS + LATCH_WORDS + DISPLAY_WORDS;
        static constexpr uint32_t DMA_CLOCK_HZ = 5000000;

        static constexpr uint16_t BIT_DIN = 1 << 0;
        static constexpr uint16_t BIT_STROBE = 1 << 1;
        static constexpr uint16_t BIT_OE = 1 << 2;
        static constexpr uint16_t BIT_RSA = 1 << 3;
        static constexpr uint16_t BIT_RSB = 1 << 4;
        static constexpr uint16_t BIT_RSC = 1 << 5;
        static constexpr uint16_t BIT_RSU3CS = 1 << 6;
        static constexpr uint16_t BIT_RSU6CS = 1 << 7;

        static void IRAM_ATTR shiftTimer();
        static uint16_t rowAddress(uint8_t row);

        void buildDmaBuffer();

        static MatrixDisplay *instance;

        volatile uint8_t matrixA[matrix::SIZE];
        volatile uint8_t matrixB[matrix::SIZE];
        volatile uint8_t *matrix;
        volatile uint8_t *matrixNew;

        I2sParallelDma dma;
        uint16_t dmaBuffer[matrix::ROWS][WORDS_PER_ROW];

        hw_timer_t *shiftTimerHandle;
        volatile uint32_t tickCount;
    };

} // namespace hardware

/**
 * @file MatrixDisplay.cpp
 * @brief Shift-register LED matrix driver with double buffering.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "hardware/MatrixDisplay.h"

#include <cstring>

#include "config.h"

namespace hardware {

    MatrixDisplay *MatrixDisplay::instance = nullptr;

    MatrixDisplay::MatrixDisplay()
        : matrix(nullptr), matrixNew(nullptr), shiftTimerHandle(nullptr), tickCount(0) {
        matrix = matrixA;
        matrixNew = matrixB;
        instance = this;
    }

    bool MatrixDisplay::begin() {
        const I2sParallelDma::Config config = {
            DMA_CLOCK_HZ,
            SPI_SCK,
            {SPI_MOSI, STROBE, OE, RSA, RSB, RSC, RSU3CS, RSU6CS}};

        if (!dma.begin(config, &dmaBuffer[0][0], matrix::ROWS * WORDS_PER_ROW)) {
            return false;
        }

        buildDmaBuffer();
        dma.start();

        shiftTimerHandle = timerBegin(1000000);
        timerAttachInterrupt(shiftTimerHandle, &shiftTimer);
        timerAlarm(shiftTimerHandle, 1000, true, 0);
        timerStart(shiftTimerHandle);
        return true;
    }

    uint16_t MatrixDisplay::rowAddress(uint8_t row) {
        const uint8_t address = 7 - row;
        uint16_t bits = 0;
        if ((address & 0b0001) != 0) {
            bits |= BIT_RSA;
        }
        if ((address & 0b0010) != 0) {
            bits |= BIT_RSB;
        }
        if ((address & 0b0100) != 0) {
            bits |= BIT_RSC;
        }
        if ((address & 0b1000) != 0) {
            bits |= BIT_RSU6CS;
        } else {
            bits |= BIT_RSU3CS;
        }
        return bits;
    }

    void MatrixDisplay::buildDmaBuffer() {
        for (uint8_t row = 0; row < matrix::ROWS; row++) {
            const uint16_t address = rowAddress(row);
            uint16_t *words = dmaBuffer[row];
            for (uint16_t bit = 0; bit < DATA_WORDS; bit++) {
                const uint16_t bitMask = 1U << (bit % 8);
                const uint16_t byteIndex = row * matrix::SHIFT_ROW_SIZE + bit / 8;
                const bool lit = (matrix[byteIndex] & bitMask) != 0;
                words[bit] = address | BIT_OE | (lit ? BIT_DIN : 0);
            }
            for (uint16_t i = 0; i < LATCH_WORDS; i++) {
                words[DATA_WORDS + i] = address | BIT_OE | BIT_STROBE;
            }
            for (uint16_t i = 0; i < DISPLAY_WORDS; i++) {
                words[DATA_WORDS + LATCH_WORDS + i] = address;
            }
        }
    }

    void IRAM_ATTR MatrixDisplay::shiftTimer() {
        if (instance != nullptr) {
            instance->tickCount++;
        }
    }

    void MatrixDisplay::clear() {
        memset(const_cast<uint8_t *>(matrix), 0, matrix::SIZE);
        memset(const_cast<uint8_t *>(matrixNew), 0, matrix::SIZE);
        buildDmaBuffer();
    }

    void IRAM_ATTR MatrixDisplay::setPixel(int8_t x, int8_t y, bool color) {
        if (x >= matrix::WIDTH || x < 0 || y >= matrix::HEIGHT || y < 0) {
            return;
        }

        const uint16_t address = matrix::byteAddress(x, y);
        const uint8_t bit = 7 - (x % 8);

        if (color) {
            matrixNew[address] |= _BV(bit);
        } else {
            matrixNew[address] &= ~_BV(bit);
        }
    }

    void MatrixDisplay::setPixelImmediate(int8_t x, int8_t y, bool color) {
        if (x >= matrix::WIDTH || x < 0 || y >= matrix::HEIGHT || y < 0) {
            return;
        }

        const uint16_t address = matrix::byteAddress(x, y);
        const uint8_t bit = 7 - (x % 8);

        if (color) {
            matrix[address] |= _BV(bit);
        } else {
            matrix[address] &= ~_BV(bit);
        }
        buildDmaBuffer();
    }

    bool IRAM_ATTR MatrixDisplay::getPixel(int8_t x, int8_t y) const {
        if (x >= matrix::WIDTH) {
            x -= matrix::WIDTH;
        }
        if (x < 0) {
            x += matrix::WIDTH;
        }
        if (y >= matrix::HEIGHT) {
            y -= matrix::HEIGHT;
        }
        if (y < 0) {
            y += matrix::HEIGHT;
        }

        const uint16_t address = matrix::byteAddress(x, y);
        const uint8_t bit = 7 - (x % 8);

        return (matrix[address] & _BV(bit)) != 0;
    }

    void MatrixDisplay::swapBuffers() {
        if (matrix == matrixA) {
            matrix = matrixB;
            matrixNew = matrixA;
        } else {
            matrix = matrixA;
            matrixNew = matrixB;
        }
        buildDmaBuffer();
    }

} // namespace hardware

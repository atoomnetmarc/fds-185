/**
 * @file MatrixGeometry.h
 * @brief Pure geometry and bit helpers for the 48x80 LED matrix.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

namespace matrix {

    constexpr uint8_t WIDTH = 48;
    constexpr uint8_t HEIGHT = 80;
    constexpr uint16_t SIZE = WIDTH * HEIGHT / 8;
    constexpr uint8_t ROWS = 16;
    constexpr uint16_t SHIFT_ROW_SIZE = WIDTH * HEIGHT / ROWS / 8;

    /**
     * @brief Map a logical pixel to its byte in the shift-register buffer.
     */
    constexpr uint16_t byteAddress(int8_t x, int8_t y) {
        const int8_t yInvert = HEIGHT - 1 - y;
        const int8_t xInvert = WIDTH - 1 - x;
        const uint8_t shiftRow = yInvert % ROWS;
        const uint8_t byteOffsetY = (yInvert / ROWS) * (WIDTH / 8);
        const uint8_t byteOffsetX = (xInvert / 8) % WIDTH;
        return static_cast<uint16_t>((shiftRow * SHIFT_ROW_SIZE) + byteOffsetX + byteOffsetY);
    }

    /**
     * @brief Count set bits in a byte.
     */
    constexpr uint8_t countBits(uint8_t value) {
        uint8_t bits = 0;
        for (uint8_t i = 0; i < 8; i++) {
            if ((value & (1U << i)) != 0U) {
                bits++;
            }
        }
        return bits;
    }

} // namespace matrix

/**
 * @file I2sParallelDma.h
 * @brief I2S LCD parallel DMA driver for the LED matrix.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace hardware {

    /**
     * @brief Streams 16-bit parallel words with I2S LCD mode and DMA.
     *
     * Each word is one clock pulse. The lower eight bits drive the matrix
     * data and control lines. The I2S WS output drives the shift clock.
     */
    class I2sParallelDma {
    public:
        struct Config {
            uint32_t clockHz;
            int clockPin;
            int dataPins[8];
        };

        bool begin(const Config &config, uint16_t *buffer, size_t wordCount);
        void start();
        void stop();
        void dumpStatus() const;

    private:
        uint16_t *buffer;
        size_t wordCount;
        void *descriptors;
        size_t descriptorCount;
    };

} // namespace hardware

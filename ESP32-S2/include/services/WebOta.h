/**
 * @file WebOta.h
 * @brief Streams an uploaded firmware image into the OTA partition.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>

#include <cstddef>

namespace config {

    /**
     * @brief Streams an uploaded firmware image into the OTA partition.
     *
     * A successful upload schedules a reboot from loop() after the response
     * is sent. This is the only wireless update path.
     */
    class WebOta {
    public:
        WebOta();

        bool begin(size_t total);
        void write(uint8_t *data, size_t len, size_t index, size_t total);
        bool finish();
        void loop();

        uint8_t progress() const;
        bool running() const;
        int error() const;

    private:
        bool runningFlag;
        uint8_t progressValue;
        int errorValue;
        uint32_t rebootAtMs;
    };

} // namespace config

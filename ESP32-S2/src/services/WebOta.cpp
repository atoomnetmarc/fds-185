/**
 * @file WebOta.cpp
 * @brief Streams an uploaded firmware image into the OTA partition.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/WebOta.h"

#include <Update.h>

namespace config {

    WebOta::WebOta()
        : runningFlag(false), progressValue(0), errorValue(0), rebootAtMs(0) {}

    uint8_t WebOta::progress() const {
        return progressValue;
    }

    bool WebOta::running() const {
        return runningFlag;
    }

    int WebOta::error() const {
        return errorValue;
    }

    bool WebOta::begin(size_t total) {
        if (!Update.begin(total, U_FLASH)) {
            errorValue = Update.getError();
            runningFlag = false;
            return false;
        }
        runningFlag = true;
        progressValue = 0;
        errorValue = 0;
        rebootAtMs = 0;
        return true;
    }

    void WebOta::write(uint8_t *data, size_t len, size_t index, size_t total) {
        if (!runningFlag) {
            return;
        }
        if (index == 0 && (len == 0 || data[0] != 0xE9)) {
            errorValue = -1;
            runningFlag = false;
            Update.abort();
            return;
        }
        if (Update.write(data, len) != len) {
            errorValue = Update.getError();
            runningFlag = false;
            Update.abort();
            return;
        }
        if (total > 0) {
            progressValue = static_cast<uint8_t>((index + len) * 100U / total);
        }
    }

    bool WebOta::finish() {
        if (!runningFlag || Update.hasError()) {
            errorValue = Update.getError();
            Update.abort();
            runningFlag = false;
            return false;
        }
        if (!Update.end(true)) {
            errorValue = Update.getError();
            runningFlag = false;
            return false;
        }
        runningFlag = false;
        progressValue = 100;
        rebootAtMs = millis() + 2000UL;
        return true;
    }

    void WebOta::loop() {
        if (rebootAtMs != 0 && millis() >= rebootAtMs) {
            ESP.restart();
        }
    }

} // namespace config

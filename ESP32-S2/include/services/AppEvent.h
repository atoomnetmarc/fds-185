/**
 * @file AppEvent.h
 * @brief Small POD events passed from the web layer to the composition root.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

namespace app {

    enum class AppEventType : uint8_t {
        AP_STOP_REQUESTED,
        CREDENTIALS_UPDATED,
    };

    struct AppEvent {
        AppEventType type;
        uint8_t reserved[3];

        static AppEvent apStopRequested() {
            return {AppEventType::AP_STOP_REQUESTED, {}};
        }
        static AppEvent credentialsUpdated() {
            return {AppEventType::CREDENTIALS_UPDATED, {}};
        }
    };

    static_assert(sizeof(AppEvent) <= 8, "AppEvent must fit a FreeRTOS queue slot");

} // namespace app

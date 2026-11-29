/**
 * @file ButtonService.h
 * @brief Poll-based long-press detector for the BOOT button.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>

#include <functional>

namespace hardware {

    /**
     * @brief Emits the long-press callback once per held key.
     */
    class ButtonService {
    public:
        ButtonService(uint8_t pin, uint32_t holdMs, std::function<void()> onLongPress);

        void begin();
        void update();

    private:
        uint8_t pin;
        uint32_t holdMs;
        std::function<void()> onLongPress;
        uint32_t pressStartMs;
        bool pressed;
        bool fired;
    };

} // namespace hardware

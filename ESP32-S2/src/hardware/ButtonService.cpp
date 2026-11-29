/**
 * @file ButtonService.cpp
 * @brief Poll-based long-press detector for the BOOT button.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "hardware/ButtonService.h"

namespace hardware {

    ButtonService::ButtonService(uint8_t pin, uint32_t holdMs, std::function<void()> onLongPress)
        : pin(pin), holdMs(holdMs), onLongPress(std::move(onLongPress)),
          pressStartMs(0), pressed(false), fired(false) {}

    void ButtonService::begin() {
        pinMode(pin, INPUT_PULLUP);
    }

    void ButtonService::update() {
        const bool down = digitalRead(pin) == LOW;
        const uint32_t now = millis();

        if (down && !pressed) {
            pressed = true;
            fired = false;
            pressStartMs = now;
            return;
        }

        if (down && pressed && !fired && (now - pressStartMs) >= holdMs) {
            fired = true;
            if (onLongPress) {
                onLongPress();
            }
            return;
        }

        if (!down && pressed) {
            pressed = false;
            fired = false;
        }
    }

} // namespace hardware

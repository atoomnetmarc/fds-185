/**
 * @file main.cpp
 * @brief Application entry point.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#include "app/GameOfLifeApplication.h"

static app::GameOfLifeApplication application;

void setup() {
    application.begin();
}

void loop() {
    application.loop();
}

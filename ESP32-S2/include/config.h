/**
 * @file config.h
 * @brief Pin map for the LED matrix.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>

// LED matrix outputs.
#define OE     3
#define STROBE 16
#define RSA    39
#define RSB    37
#define RSC    35
#define RSU3CS 33
#define RSU6CS 18

// SPI bus pins (MOSI 11, SCK 7).
#define SPI_MOSI 11
#define SPI_SCK  7

// BOOT button: long press starts the config AP, holding clears the matrix.
#define BTN_CONFIG 0

// Onboard status LED.
#define LED_PCB 2

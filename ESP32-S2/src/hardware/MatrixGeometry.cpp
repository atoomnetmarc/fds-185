/**
 * @file MatrixGeometry.cpp
 * @brief Translation unit for the pure matrix geometry helpers.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "hardware/MatrixGeometry.h"

static_assert(matrix::SIZE == 480, "Unexpected matrix buffer size");
static_assert(matrix::SHIFT_ROW_SIZE == 30, "Unexpected shift row size");

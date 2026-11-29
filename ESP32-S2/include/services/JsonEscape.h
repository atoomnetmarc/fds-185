/**
 * @file JsonEscape.h
 * @brief Dependency-free JSON string escaping.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstddef>

namespace config {

    /**
     * @brief Append a JSON-escaped copy of src to dst at pos.
     * @return New position, or SIZE_MAX when dst is too small.
     */
    size_t appendEscaped(char *dst, size_t dstSize, size_t pos, const char *src);

    /**
     * @brief Write a JSON-escaped copy of src into dst.
     * @return Number of characters written, or 0 when dst is too small.
     */
    size_t escapeJson(const char *src, char *dst, size_t dstSize);

} // namespace config

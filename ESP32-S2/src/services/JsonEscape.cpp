/**
 * @file JsonEscape.cpp
 * @brief Dependency-free JSON string escaping.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/JsonEscape.h"

#include <cstdint>
#include <cstdio>

namespace config {

    size_t appendEscaped(char *dst, size_t dstSize, size_t pos, const char *src) {
        if (dst == nullptr || dstSize == 0 || pos >= dstSize) {
            return SIZE_MAX;
        }

        auto put = [&](const char *text, size_t len) -> bool {
            for (size_t i = 0; i < len; i++) {
                if (pos + 1 >= dstSize) {
                    return false;
                }
                dst[pos++] = text[i];
            }
            return true;
        };

        const auto *p = reinterpret_cast<const unsigned char *>(src != nullptr ? src : "");
        for (; *p != '\0'; p++) {
            const char *esc = nullptr;
            size_t escLen = 0;
            char hex[7];
            switch (*p) {
                case '"':
                    esc = "\\\"";
                    escLen = 2;
                    break;
                case '\\':
                    esc = "\\\\";
                    escLen = 2;
                    break;
                case '\b':
                    esc = "\\b";
                    escLen = 2;
                    break;
                case '\f':
                    esc = "\\f";
                    escLen = 2;
                    break;
                case '\n':
                    esc = "\\n";
                    escLen = 2;
                    break;
                case '\r':
                    esc = "\\r";
                    escLen = 2;
                    break;
                case '\t':
                    esc = "\\t";
                    escLen = 2;
                    break;
                default:
                    if (*p < 0x20) {
                        snprintf(hex, sizeof(hex), "\\u%04X", static_cast<unsigned>(*p));
                        esc = hex;
                        escLen = 6;
                    } else {
                        const char c = static_cast<char>(*p);
                        if (!put(&c, 1)) {
                            dst[pos] = '\0';
                            return SIZE_MAX;
                        }
                        continue;
                    }
                    break;
            }
            if (!put(esc, escLen)) {
                dst[pos] = '\0';
                return SIZE_MAX;
            }
        }
        dst[pos] = '\0';
        return pos;
    }

    size_t escapeJson(const char *src, char *dst, size_t dstSize) {
        const size_t pos = appendEscaped(dst, dstSize, 0, src);
        return pos == SIZE_MAX ? 0 : pos;
    }

} // namespace config

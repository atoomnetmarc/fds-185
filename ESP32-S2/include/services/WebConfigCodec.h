/**
 * @file WebConfigCodec.h
 * @brief JSON serialization and parsing for runtime configuration.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstddef>

#include "services/ConfigTypes.h"

namespace config {

    bool parseWifiNetworks(const char *json, WifiNetwork *out, size_t maxCount, size_t *outCount);
    bool wifiNetworksToJson(const WifiNetwork *networks, size_t count, char *out, size_t outSize, bool includePass);
    bool parseTimeConfig(const char *json, TimeConfig *out);
    bool timeConfigToJson(const TimeConfig &time, char *out, size_t outSize);

} // namespace config

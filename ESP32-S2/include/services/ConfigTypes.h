/**
 * @file ConfigTypes.h
 * @brief Arduino-free configuration value types shared by storage and codecs.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstddef>

namespace config {

    constexpr size_t CFG_MAX_WIFI_NETWORKS = 10;
    constexpr size_t CFG_MAX_SSID_LEN = 33;
    constexpr size_t CFG_MAX_PASS_LEN = 65;
    constexpr size_t CFG_MAX_NTP_SERVERS = 3;
    constexpr size_t CFG_MAX_TZ_LEN = 64;

    struct WifiNetwork {
        char ssid[CFG_MAX_SSID_LEN];
        char pass[CFG_MAX_PASS_LEN];
    };

    struct TimeConfig {
        char timezone[CFG_MAX_TZ_LEN];
        char ntpServer[CFG_MAX_NTP_SERVERS][CFG_MAX_TZ_LEN];
    };

} // namespace config

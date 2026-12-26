/**
 * @file NvsKeys.h
 * @brief NVS namespace and key constants. The ConfigStore library defines the key names in use.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

namespace fds185 {

    constexpr const char *NVS_NAMESPACE = "fds185";
    constexpr const char *NVS_KEY_HOSTNAME = "hostname";
    constexpr const char *NVS_KEY_PASSWORD_SALT = "pw_salt";
    constexpr const char *NVS_KEY_PASSWORD_HASH = "pw_hash";
    constexpr const char *NVS_KEY_SESSION_TOKEN = "session";
    constexpr const char *NVS_KEY_WIFI_CFG = "wifi_cfg";
    constexpr const char *NVS_KEY_TIME_CFG = "time_cfg";

} // namespace fds185

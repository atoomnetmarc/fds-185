/**
 * @file ConfigStore.h
 * @brief Deep module - the single window on all runtime configuration.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>

#include <cstddef>

#include "SerialCli.h"
#include "services/ConfigTypes.h"

namespace config {

    /**
     * @brief Typed interface over NVS persistence and built-in defaults.
     *
     * The device password is stored as a salted SHA-256 hash. The session
     * token is persisted so it survives a reboot.
     */
    class ConfigStore {
    public:
        ConfigStore();

        bool begin();

        const char *getHostname() const;
        bool setHostname(const char *name);

        bool passwordConfigured() const;
        bool verifyDevicePassword(const char *password) const;
        bool setDevicePassword(const char *password);

        const char *getSessionToken() const;
        bool setSessionToken(const char *token);

        size_t getWifiNetworkCount() const;
        const WifiNetwork &getWifiNetwork(size_t index) const;
        bool setWifiNetworks(const WifiNetwork *networks, size_t count);

        const TimeConfig &getTimeConfig() const;
        bool setTimeConfig(const TimeConfig &time);

        void registerCommands(cli::SerialCli &cli);
        bool factoryReset();

    private:
        char hostname[33];
        char passwordSalt[33];
        char passwordHash[65];
        char sessionToken[33];
        WifiNetwork wifi[CFG_MAX_WIFI_NETWORKS];
        size_t wifiCount;
        TimeConfig time;
    };

} // namespace config

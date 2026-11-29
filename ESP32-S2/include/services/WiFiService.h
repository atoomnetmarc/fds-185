/**
 * @file WiFiService.h
 * @brief WiFi station manager with a connection state machine.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>
#include <WiFiGeneric.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>
#include <cstddef>

#include "SerialCli.h"
#include "services/ConfigStore.h"

namespace wifi {

    enum class State : uint8_t {
        IDLE,
        CONNECTING,
        CONNECTED,
    };

    enum class Reason : uint8_t {
        BOOT,
        USER_MANUAL,
        CREDENTIALS_UPDATED,
    };

    /**
     * @brief A dedicated task tries each configured network in order.
     *
     * Arduino auto-reconnect is disabled; the state machine owns all retries.
     * The config AP pauses station connecting while active.
     */
    class WiFiService {
    public:
        explicit WiFiService(config::ConfigStore &store);
        ~WiFiService();

        WiFiService(const WiFiService &) = delete;
        WiFiService &operator=(const WiFiService &) = delete;

        bool begin();

        void request(Reason reason);
        size_t reloadNetworks();
        void pause();
        void resume();
        bool scanAndConnect();

        State getState() const {
            return state.load();
        }
        bool isSuppressed() const {
            return suppressed.load();
        }
        size_t getNetworkCount() const {
            return networkCount;
        }
        const char *getMdnsName() const {
            return mdnsName[0] == '\0' ? "inactive" : mdnsName;
        }
        const char *getIpv6Address();

        void registerCommands(cli::SerialCli &cli);

    private:
        static void taskFunction(void *param);
        void runLoop();
        void setState(State newState);
        static void onWiFiEvent(WiFiEvent_t event);
        void handleEvent(WiFiEvent_t event);

        config::ConfigStore &store;
        TaskHandle_t taskHandle;

        config::WifiNetwork networks[config::CFG_MAX_WIFI_NETWORKS];
        size_t networkCount;
        std::atomic<uint8_t> currentIndex;
        std::atomic<State> state;
        std::atomic<bool> requestPending;
        std::atomic<bool> suppressed;
        std::atomic<bool> disconnectPending;
        uint32_t attemptStartMs;
        char mdnsName[40];
        char ipv6Address[112];

        static constexpr uint32_t CONNECT_TIMEOUT_MS = 20000;
        static constexpr uint32_t SCAN_RETRY_DELAY_MS = 30000;
    };

} // namespace wifi

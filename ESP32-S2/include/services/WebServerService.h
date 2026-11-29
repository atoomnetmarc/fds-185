/**
 * @file WebServerService.h
 * @brief Always-on web server with an on-demand config AP.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <atomic>
#include <memory>

#include "SerialCli.h"
#include "services/ConfigStore.h"
#include "services/WebApiHandlers.h"
#include "services/WebOta.h"
#include "services/WebSession.h"

namespace wifi {
    class WiFiService;
}

namespace config {

    /**
     * @brief Serves the baked-in web UI and REST endpoints backed by ConfigStore.
     *
     * The config AP uses WPA2 with a generated password and runs a captive
     * DNS server. It pauses station connecting while active.
     */
    class WebServerService {
    public:
        explicit WebServerService(ConfigStore &store, QueueHandle_t appEventQueue);

        bool begin();
        void end();
        bool isRunning() const;
        bool isApActive() const;

        size_t sseClients() const;
        bool uploadRunning() const;
        uint8_t uploadProgress() const;
        int uploadError() const;

        const char *getApPassword() const {
            return apPassword;
        }

        bool startConfigAp();
        void stopConfigAp();

        void loop();
        void registerCommands(cli::SerialCli &cli);

        void setClearMatrixCallback(ClearMatrixCallback callback) {
            clearMatrixCallback = callback;
        }

        void setWifiService(wifi::WiFiService &service) {
            wifiService = &service;
        }

    private:
        void registerRoutes();
        void generateApCredentials();
        void updateNetworkInfo();
        void buildStateJson();
        void broadcastState();

        ConfigStore &store;
        QueueHandle_t appEventQueue;
        WebSession session;
        WebOta webOta;
        AsyncWebServer server;
        std::unique_ptr<AsyncEventSource> eventStream;
        std::unique_ptr<DNSServer> dnsServer;
        ClearMatrixCallback clearMatrixCallback;
        wifi::WiFiService *wifiService;
        char ipv6Text[112];
        char mdnsText[40];
        std::atomic<bool> apActive;
        char apName[24];
        char apPassword[13];
        char stateJson[1024];
        bool running;
        uint32_t lastStreamMs;
    };

} // namespace config

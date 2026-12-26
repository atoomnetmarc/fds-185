/**
 * @file WiFiService.cpp
 * @brief WiFi station manager with a connection state machine.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/WiFiService.h"

#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#if !defined(ESP_ARDUINO_VERSION_MAJOR) || ESP_ARDUINO_VERSION_MAJOR < 3
#include <IPv6Address.h>
#include <esp_netif.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace wifi {

    namespace {
        WiFiService *instance = nullptr;
        constexpr const char *TAG = "WiFi";

        const char *stateName(State s) {
            switch (s) {
                case State::IDLE:
                    return "idle";
                case State::CONNECTING:
                    return "connecting";
                case State::CONNECTED:
                    return "connected";
            }
            return "unknown";
        }
    } // namespace

    WiFiService::WiFiService(config::ConfigStore &store)
        : store(store), taskHandle(nullptr), networks{}, networkCount(0), currentIndex(0),
          state(State::IDLE), requestPending(false), suppressed(false), disconnectPending(false),
          attemptStartMs(0), mdnsName{}, ipv6Address{} {}

    WiFiService::~WiFiService() {
        if (taskHandle != nullptr) {
            vTaskDeleteWithCaps(taskHandle);
        }
        instance = nullptr;
    }

    const char *WiFiService::getIpv6Address() {
        ipv6Address[0] = '\0';
        if (!WiFi.isConnected()) {
            return ipv6Address;
        }
        char global[48] = {};
        char linkLocal[48] = {};
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
        snprintf(global, sizeof(global), "%s", WiFi.globalIPv6().toString().c_str());
        snprintf(linkLocal, sizeof(linkLocal), "%s", WiFi.linkLocalIPv6().toString().c_str());
#else
        esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        if (netif == nullptr) {
            return ipv6Address;
        }
        esp_ip6_addr_t addr;
        if (esp_netif_get_ip6_global(netif, &addr) == ESP_OK) {
            snprintf(global, sizeof(global), "%s", IPv6Address(addr.addr).toString().c_str());
        }
        if (esp_netif_get_ip6_linklocal(netif, &addr) == ESP_OK) {
            snprintf(linkLocal, sizeof(linkLocal), "%s", IPv6Address(addr.addr).toString().c_str());
        }
#endif

        if (global[0] != '\0' && linkLocal[0] != '\0' && strcmp(global, linkLocal) != 0) {
            snprintf(ipv6Address, sizeof(ipv6Address), "%s, %s", global, linkLocal);
        } else if (global[0] != '\0') {
            snprintf(ipv6Address, sizeof(ipv6Address), "%s", global);
        } else if (linkLocal[0] != '\0') {
            snprintf(ipv6Address, sizeof(ipv6Address), "%s", linkLocal);
        }
        return ipv6Address;
    }

    size_t WiFiService::reloadNetworks() {
        networkCount = 0;
        for (size_t i = 0; i < config::CFG_MAX_WIFI_NETWORKS; i++) {
            const config::WifiNetwork &net = store.wifiNetwork(i);
            if (net.ssid[0] == '\0') {
                continue;
            }
            networks[networkCount++] = net;
        }
        currentIndex.store(0);
        return networkCount;
    }

    bool WiFiService::begin() {
        reloadNetworks();
        WiFi.useStaticBuffers(true);
        WiFi.setHostname(store.hostname());
        WiFi.setSleep(WIFI_PS_NONE);
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(false);

        if (MDNS.begin(store.hostname())) {
            snprintf(mdnsName, sizeof(mdnsName), "%s.local", store.hostname());
        } else {
            ESP_LOGW(TAG, "mDNS responder failed to start");
        }

        instance = this;
        WiFi.onEvent(onWiFiEvent);

        if (xTaskCreateWithCaps(taskFunction, "WiFi", 4096, this, 5, &taskHandle,
                                MALLOC_CAP_SPIRAM) != pdPASS) {
            ESP_LOGE(TAG, "Failed to create task");
            return false;
        }
        request(Reason::BOOT);
        return true;
    }

    void WiFiService::setState(State newState) {
        state.store(newState);
    }

    void WiFiService::request(Reason reason) {
        if (reason == Reason::CREDENTIALS_UPDATED) {
            reloadNetworks();
        }
        requestPending.store(true);
        ESP_LOGI(TAG, "Connect requested (%u), %u network(s)", static_cast<unsigned>(reason),
                 static_cast<unsigned>(networkCount));
    }

    void WiFiService::pause() {
        suppressed.store(true);
        requestPending.store(false);
        disconnectPending.store(false);
        WiFi.disconnect(false);
        setState(State::IDLE);
    }

    void WiFiService::resume() {
        suppressed.store(false);
        if (networkCount > 0) {
            requestPending.store(true);
        }
    }

    bool WiFiService::scanAndConnect() {
        // The blocking scan can take longer than the watchdog timeout.
        disableLoopWDT();
        const int n = WiFi.scanNetworks();
        enableLoopWDT();
        ESP_LOGI(TAG, "Scan found %d network(s)", n);
        int best = -1;
        int bestRssi = -1000;
        for (int i = 0; i < n; i++) {
            const std::string ssid = WiFi.SSID(i).c_str();
            for (size_t j = 0; j < networkCount; j++) {
                if (ssid == networks[j].ssid && WiFi.RSSI(i) > bestRssi) {
                    best = static_cast<int>(j);
                    bestRssi = WiFi.RSSI(i);
                }
            }
        }
        WiFi.scanDelete();
        if (best < 0) {
            return false;
        }
        currentIndex.store(static_cast<uint8_t>(best));
        request(Reason::USER_MANUAL);
        return true;
    }

    void WiFiService::taskFunction(void *param) {
        static_cast<WiFiService *>(param)->runLoop();
    }

    void WiFiService::runLoop() {
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(200));
            if (suppressed.load() || !requestPending.load()) {
                continue;
            }
            if (networkCount == 0) {
                setState(State::IDLE);
                requestPending.store(false);
                continue;
            }

            disconnectPending.store(false);
            setState(State::CONNECTING);
            const uint8_t index = static_cast<uint8_t>(currentIndex.load() % networkCount);
            currentIndex.store(index);
            const config::WifiNetwork &net = networks[index];
            ESP_LOGI(TAG, "Connecting to '%s'", net.ssid);
            WiFi.begin(net.ssid, net.pass);
            attemptStartMs = millis();

            while (millis() - attemptStartMs < CONNECT_TIMEOUT_MS) {
                if (WiFi.isConnected()) {
                    setState(State::CONNECTED);
                    requestPending.store(false);
                    break;
                }
                if (suppressed.load() || !requestPending.load() || disconnectPending.load()) {
                    break;
                }
                vTaskDelay(pdMS_TO_TICKS(200));
            }

            if (!WiFi.isConnected()) {
                currentIndex.store(static_cast<uint8_t>((currentIndex.load() + 1) % networkCount));
                setState(State::IDLE);
                if (!suppressed.load()) {
                    vTaskDelay(pdMS_TO_TICKS(SCAN_RETRY_DELAY_MS));
                }
            }
        }
    }

    void WiFiService::onWiFiEvent(WiFiEvent_t event) {
        if (instance != nullptr) {
            instance->handleEvent(event);
        }
    }

    void WiFiService::handleEvent(WiFiEvent_t event) {
        switch (event) {
            case ARDUINO_EVENT_WIFI_AP_START:
                WiFi.softAPsetHostname(store.hostname());
                WiFi.softAPenableIPv6();
                break;
            case ARDUINO_EVENT_WIFI_STA_START:
                WiFi.setHostname(store.hostname());
                break;
            case ARDUINO_EVENT_WIFI_STA_CONNECTED:
                ESP_LOGI(TAG, "Connected to '%s'", WiFi.SSID().c_str());
                if (!WiFi.enableIPv6()) {
                    ESP_LOGW(TAG, "Failed to enable IPv6 on station interface");
                }
                setState(State::CONNECTED);
                break;
            case ARDUINO_EVENT_WIFI_STA_GOT_IP: {
                ESP_LOGI(TAG, "IPv4 %s", WiFi.localIP().toString().c_str());
                const config::TimeConfig &timeCfg = store.timeConfig();
                const char *servers[config::CFG_MAX_NTP_SERVERS] = {};
                size_t count = 0;
                for (size_t i = 0; i < config::CFG_MAX_NTP_SERVERS; i++) {
                    if (timeCfg.ntpServer[i][0] != '\0') {
                        servers[count++] = timeCfg.ntpServer[i];
                    }
                }
                configTzTime(timeCfg.timezone, servers[0], servers[1], servers[2]);
                break;
            }
            case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
                ESP_LOGI(TAG, "Disconnected");
                setState(State::IDLE);
                disconnectPending.store(true);
                if (!suppressed.load()) {
                    requestPending.store(true);
                }
                break;
            default:
                break;
        }
    }

    void WiFiService::registerCommands(cli::SerialCli &cli) {
        auto cmdWifi = [this](int argc, char **argv) {
            const char *sub = argc >= 2 ? argv[1] : "status";
            if (strcmp(sub, "status") == 0) {
                Serial.printf("wifi state: %s%s\r\n", stateName(getState()),
                              isSuppressed() ? " (suppressed: portal active)" : "");
                Serial.printf("configured networks: %u\r\n", static_cast<unsigned>(networkCount));
                for (size_t i = 0; i < networkCount; i++) {
                    Serial.printf("  [%u] '%s'\r\n", static_cast<unsigned>(i), networks[i].ssid);
                }
                if (WiFi.isConnected()) {
                    Serial.printf("sta: ssid='%s', channel=%d, rssi=%d\r\n", WiFi.SSID().c_str(),
                                  WiFi.channel(), WiFi.RSSI());
                    Serial.printf("ip:  %s\r\n", WiFi.localIP().toString().c_str());
                    const char *ip6 = getIpv6Address();
                    Serial.printf("ip6: %s\r\n", ip6[0] == '\0' ? "none" : ip6);
                }
                Serial.printf("mdns: %s\r\n", getMdnsName());
                return;
            }
            if (strcmp(sub, "scan") == 0) {
                Serial.println(scanAndConnect() ? F("wifi: connect attempt started")
                                                : F("wifi: no configured network in range"));
                return;
            }
            if (strcmp(sub, "connect") == 0) {
                request(Reason::USER_MANUAL);
                Serial.println(F("wifi: connect requested"));
                return;
            }
            if (strcmp(sub, "disconnect") == 0) {
                WiFi.disconnect(false);
                setState(State::IDLE);
                Serial.println(F("wifi: disconnected"));
                return;
            }
            if (strcmp(sub, "set") == 0) {
                if (argc < 5) {
                    Serial.println(F("usage: wifi set <index> <ssid> <pass>"));
                    return;
                }
                const int index = atoi(argv[2]);
                if (index < 1 || index > static_cast<int>(config::CFG_MAX_WIFI_NETWORKS)) {
                    Serial.printf("wifi: index out of range (1..%u)\r\n",
                                  static_cast<unsigned>(config::CFG_MAX_WIFI_NETWORKS));
                    return;
                }
                config::WifiNetwork updated[config::CFG_MAX_WIFI_NETWORKS];
                size_t count = store.wifiNetworkCount();
                for (size_t i = 0; i < count && i < config::CFG_MAX_WIFI_NETWORKS; i++) {
                    updated[i] = store.wifiNetwork(i);
                }
                strncpy(updated[index - 1].ssid, argv[3], config::CFG_MAX_SSID_LEN - 1);
                updated[index - 1].ssid[config::CFG_MAX_SSID_LEN - 1] = '\0';
                strncpy(updated[index - 1].pass, argv[4], config::CFG_MAX_PASS_LEN - 1);
                updated[index - 1].pass[config::CFG_MAX_PASS_LEN - 1] = '\0';
                if (count < static_cast<size_t>(index)) {
                    count = static_cast<size_t>(index);
                }
                if (store.setWifiNetworks(updated, count)) {
                    reloadNetworks();
                    request(Reason::CREDENTIALS_UPDATED);
                    Serial.printf("wifi: slot %d set\r\n", index);
                } else {
                    Serial.println(F("wifi: set failed"));
                }
                return;
            }
            Serial.println(F("usage: wifi status|scan|connect|disconnect|set <idx> <ssid> <pass>"));
        };
        cli.registerCommand({"wifi", cmdWifi, "WiFi diagnostics and configuration"});
    }

} // namespace wifi

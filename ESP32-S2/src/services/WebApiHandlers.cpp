/**
 * @file WebApiHandlers.cpp
 * @brief REST route registration for the port-80 server.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/WebApiHandlers.h"

#include <WiFi.h>
#include <esp_mac.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "BuildInfo.h"
#include "services/AppEvent.h"
#include "services/ConfigStore.h"
#include "services/JsonEscape.h"
#include "services/WebConfigCodec.h"
#include "services/WebOta.h"
#include "services/WebSession.h"

namespace config {

    namespace {

        constexpr size_t MAX_JSON_BODY = 4096;

        void sendJson(AsyncWebServerRequest *request, int code, const char *json) {
            AsyncWebServerResponse *response = request->beginResponse(code, "application/json", json);
            response->addHeader("X-Content-Type-Options", "nosniff");
            request->send(response);
        }

        void sendOk(AsyncWebServerRequest *request, bool ok) {
            sendJson(request, ok ? 200 : 400, ok ? "{\"ok\":true}" : "{\"ok\":false}");
        }

        void sendLocked(AsyncWebServerRequest *request) {
            sendJson(request, 401, "{\"ok\":false,\"error\":\"locked\"}");
        }

        bool unlocked(AsyncWebServerRequest *request, WebSession &session,
                      const std::atomic<bool> &apActive) {
            return session.isUnlocked(request, apActive.load());
        }

        void collectJsonBody(AsyncWebServerRequest *request, uint8_t *data,
                             size_t len, size_t index, size_t total) {
            if (index == 0) {
                request->_tempObject = (total < MAX_JSON_BODY) ? calloc(total + 1, 1) : nullptr;
            }
            auto *body = static_cast<char *>(request->_tempObject);
            if (body == nullptr || index + len > total) {
                return;
            }
            memcpy(body + index, data, len);
        }

        const char *jsonBody(AsyncWebServerRequest *request) {
            const auto *body = static_cast<const char *>(request->_tempObject);
            return body != nullptr ? body : "";
        }

        void handleStatus(AsyncWebServerRequest *request, ConfigStore &store,
                          WebSession &session, WebOta &webOta, const std::atomic<bool> &apActive,
                          const char *apPassword, const char *ipv6, const char *mdns) {
            char json[1024];
            buildStatusJson(store, session, webOta, apActive, apPassword, ipv6, mdns, json,
                            sizeof(json));
            sendJson(request, 200, json);
        }

        void handleSession(AsyncWebServerRequest *request, WebSession &session,
                           const std::atomic<bool> &apActive) {
            char json[96];
            snprintf(json, sizeof(json), "{\"unlocked\":%s,\"passwordConfigured\":%s}",
                     session.isUnlocked(request, apActive.load()) ? "true" : "false",
                     session.passwordConfigured() ? "true" : "false");
            sendJson(request, 200, json);
        }

        void handleLogin(AsyncWebServerRequest *request, WebSession &session) {
            if (!request->hasParam("password", true) ||
                !session.login(request, request->getParam("password", true)->value().c_str())) {
                sendJson(request, 401, "{\"ok\":false,\"error\":\"wrong password\"}");
            }
        }

        void handleLogout(AsyncWebServerRequest *request, WebSession &session) {
            session.logout(request);
        }

        void handleRegenerate(AsyncWebServerRequest *request, WebSession &session) {
            char password[13];
            if (!session.regenerate(request, password, sizeof(password))) {
                sendOk(request, false);
                return;
            }
            char json[64];
            snprintf(json, sizeof(json), "{\"ok\":true,\"password\":\"%s\"}", password);
            sendJson(request, 200, json);
        }

        void handleHostname(AsyncWebServerRequest *request, ConfigStore &store) {
            if (!request->hasParam("hostname", true)) {
                sendOk(request, false);
                return;
            }
            sendOk(request, store.setHostname(request->getParam("hostname", true)->value().c_str()));
        }

        void handleOtaUpload(AsyncWebServerRequest *request, WebOta &webOta) {
            if (!webOta.finish()) {
                sendJson(request, 500, "{\"ok\":false,\"error\":\"upload failed\"}");
                return;
            }
            sendJson(request, 200, "{\"ok\":true,\"reboot\":true}");
        }

        void handleOtaUploadBody(AsyncWebServerRequest *request, uint8_t *data,
                                 size_t len, size_t index, size_t total, WebOta &webOta) {
            (void)request;
            if (index == 0 && !webOta.begin(total)) {
                return;
            }
            webOta.write(data, len, index, total);
        }

        void handleWifiGet(AsyncWebServerRequest *request, ConfigStore &store, bool includePass) {
            char json[2048];
            WifiNetwork networks[CFG_MAX_WIFI_NETWORKS];
            const size_t count = store.getWifiNetworkCount();
            for (size_t i = 0; i < count; i++) {
                networks[i] = store.getWifiNetwork(i);
            }
            wifiNetworksToJson(networks, count, json, sizeof(json), includePass);
            sendJson(request, 200, json);
        }

        void handleWifiPost(AsyncWebServerRequest *request, ConfigStore &store,
                            QueueHandle_t appEventQueue) {
            const char *body = jsonBody(request);
            if (body[0] == '\0') {
                sendJson(request, 400, "{\"ok\":false,\"error\":\"missing body\"}");
                return;
            }
            WifiNetwork networks[CFG_MAX_WIFI_NETWORKS];
            size_t count = 0;
            if (!parseWifiNetworks(body, networks, CFG_MAX_WIFI_NETWORKS, &count) || count == 0) {
                sendJson(request, 400, "{\"ok\":false,\"error\":\"no valid networks\"}");
                return;
            }
            if (!store.setWifiNetworks(networks, count)) {
                sendJson(request, 500, "{\"ok\":false,\"error\":\"config write failed\"}");
                return;
            }
            sendOk(request, true);
            if (appEventQueue != nullptr) {
                app::AppEvent ev = app::AppEvent::apStopRequested();
                xQueueSend(appEventQueue, &ev, 0);
                ev = app::AppEvent::credentialsUpdated();
                xQueueSend(appEventQueue, &ev, 0);
            }
        }

        void handleTimeGet(AsyncWebServerRequest *request, ConfigStore &store) {
            char json[512];
            timeConfigToJson(store.getTimeConfig(), json, sizeof(json));
            sendJson(request, 200, json);
        }

        void handleTimePost(AsyncWebServerRequest *request, ConfigStore &store) {
            const char *body = jsonBody(request);
            if (body[0] == '\0') {
                sendJson(request, 400, "{\"ok\":false,\"error\":\"missing body\"}");
                return;
            }
            TimeConfig tc = store.getTimeConfig();
            if (!parseTimeConfig(body, &tc)) {
                sendJson(request, 400, "{\"ok\":false,\"error\":\"invalid time config\"}");
                return;
            }
            if (!store.setTimeConfig(tc)) {
                sendJson(request, 500, "{\"ok\":false,\"error\":\"config write failed\"}");
                return;
            }
            sendOk(request, true);
        }

        void handleDevice(AsyncWebServerRequest *request, ConfigStore &store) {
            char json[512];
            snprintf(json, sizeof(json),
                     "{\"hostname\":\"%s\",\"version\":\"%s\",\"git\":\"%s\","
                     "\"dirty\":%u,\"build\":\"%s\",\"env\":\"%s\"}",
                     store.getHostname(), PRODUCT_VERSION, FW_GIT_SHA,
                     static_cast<unsigned>(FW_DIRTY), FW_BUILD_DATE, FW_ENV_NAME);
            sendJson(request, 200, json);
        }

    } // namespace

    void buildStatusJson(ConfigStore &store, WebSession &session, WebOta &webOta,
                         const std::atomic<bool> &apActive, const char *apPassword,
                         const char *ipv6, const char *mdns, char *out, size_t outSize) {
        uint8_t mac[6];
        esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
        char macStr[18];
        snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

        const bool ap = apActive.load();
        char ip[16];
        snprintf(ip, sizeof(ip), "%s",
                 (ap ? WiFi.softAPIP() : WiFi.localIP()).toString().c_str());
        char escaped[CFG_MAX_SSID_LEN * 6];
        escapeJson(WiFi.SSID().c_str(), escaped, sizeof(escaped));
        char escapedMdns[CFG_MAX_SSID_LEN * 6];
        escapeJson(mdns != nullptr ? mdns : "", escapedMdns, sizeof(escapedMdns));

        snprintf(out, outSize,
                 "{\"hostname\":\"%s\",\"version\":\"%s\",\"uptime\":%lu,"
                 "\"freeHeap\":%lu,\"minFreeHeap\":%lu,\"ip\":\"%s\",\"ip6\":\"%s\","
                 "\"apIP\":\"%s\",\"mdns\":\"%s\","
                 "\"mac\":\"%s\",\"stations\":%d,\"apActive\":%s,\"apSsid\":\"%s\","
                 "\"passwordConfigured\":%s,\"otaRunning\":%s,\"otaProgress\":%u,"
                 "\"connected\":%s,\"ssid\":\"%s\",\"rssi\":%d,\"channel\":%d,"
                 "\"portal\":%s,\"apPassword\":\"%s\"}",
                 store.getHostname(), PRODUCT_VERSION,
                 static_cast<unsigned long>(millis() / 1000UL),
                 static_cast<unsigned long>(ESP.getFreeHeap()),
                 static_cast<unsigned long>(ESP.getMinFreeHeap()),
                 ip, ipv6 != nullptr ? ipv6 : "", WiFi.softAPIP().toString().c_str(), escapedMdns,
                 macStr, WiFi.softAPgetStationNum(), ap ? "true" : "false", store.getHostname(),
                 session.passwordConfigured() ? "true" : "false",
                 webOta.running() ? "true" : "false",
                 static_cast<unsigned int>(webOta.progress()),
                 WiFi.isConnected() ? "true" : "false", escaped,
                 WiFi.isConnected() ? WiFi.RSSI() : 0,
                 WiFi.isConnected() ? WiFi.channel() : 0,
                 ap ? "true" : "false", apPassword != nullptr ? apPassword : "");
    }

    void registerApiHandlers(AsyncWebServer &server, QueueHandle_t appEventQueue,
                             ConfigStore &store, WebSession &session, WebOta &webOta,
                             const std::atomic<bool> &apActive, const char *apPassword,
                             const char *ipv6, const char *mdns, ClearMatrixCallback clearMatrix) {
        server.on("/api/status", HTTP_GET, [&store, &session, &webOta, &apActive, apPassword,
                                            ipv6, mdns](AsyncWebServerRequest *request) {
            handleStatus(request, store, session, webOta, apActive, apPassword, ipv6, mdns);
        });
        server.on("/api/session", HTTP_GET, [&session, &apActive](AsyncWebServerRequest *request) {
            handleSession(request, session, apActive);
        });
        server.on("/api/login", HTTP_POST, [&session](AsyncWebServerRequest *request) {
            handleLogin(request, session);
        });
        server.on("/api/logout", HTTP_POST, [&session](AsyncWebServerRequest *request) {
            handleLogout(request, session);
        });
        server.on("/api/regenerate", HTTP_POST, [&session, &apActive](AsyncWebServerRequest *request) {
            if (!unlocked(request, session, apActive)) {
                sendLocked(request);
                return;
            }
            handleRegenerate(request, session);
        });
        server.on("/api/hostname", HTTP_POST, [&store, &session, &apActive](AsyncWebServerRequest *request) {
            if (!unlocked(request, session, apActive)) {
                sendLocked(request);
                return;
            }
            handleHostname(request, store);
        });
        server.on("/api/ota/upload", HTTP_POST, [&webOta, &session, &apActive](AsyncWebServerRequest *request) {
                       if (!unlocked(request, session, apActive)) {
                           sendLocked(request);
                           return;
                       }
                       handleOtaUpload(request, webOta); }, nullptr, [&webOta, &session, &apActive](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
                       if (unlocked(request, session, apActive)) {
                           handleOtaUploadBody(request, data, len, index, total, webOta);
                       } });
        server.on("/api/wifi", HTTP_GET, [&store, &session, &apActive](AsyncWebServerRequest *request) {
            handleWifiGet(request, store, unlocked(request, session, apActive));
        });
        server.on("/api/wifi", HTTP_POST, [&store, &session, &apActive, appEventQueue](AsyncWebServerRequest *request) {
                       if (!unlocked(request, session, apActive)) {
                           sendLocked(request);
                           return;
                       }
                       handleWifiPost(request, store, appEventQueue); }, nullptr, [&session, &apActive](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
                       if (unlocked(request, session, apActive)) {
                           collectJsonBody(request, data, len, index, total);
                       } });
        server.on("/api/time", HTTP_GET, [&store](AsyncWebServerRequest *request) {
            handleTimeGet(request, store);
        });
        server.on("/api/time", HTTP_POST, [&store, &session, &apActive](AsyncWebServerRequest *request) {
                       if (!unlocked(request, session, apActive)) {
                           sendLocked(request);
                           return;
                       }
                       handleTimePost(request, store); }, nullptr, [&session, &apActive](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
                       if (unlocked(request, session, apActive)) {
                           collectJsonBody(request, data, len, index, total);
                       } });
        server.on("/api/device", HTTP_GET, [&store](AsyncWebServerRequest *request) {
            handleDevice(request, store);
        });
        if (clearMatrix != nullptr) {
            server.on("/api/matrix/clear", HTTP_POST, [&session, &apActive, clearMatrix](AsyncWebServerRequest *request) {
                if (!unlocked(request, session, apActive)) {
                    sendLocked(request);
                    return;
                }
                clearMatrix();
                sendOk(request, true);
            });
        }
    }

} // namespace config

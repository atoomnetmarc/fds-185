/**
 * @file WebServerService.cpp
 * @brief Always-on web server with an on-demand config AP.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/WebServerService.h"

#include <WiFi.h>
#include <esp_log.h>
#include <esp_mac.h>

#include <cstdio>
#include <cstring>

#include "WebContent.h"
#include "config.h"
#include "services/WebApiHandlers.h"
#include "services/WiFiService.h"

namespace config {

    namespace {
        constexpr const char *TAG = "WebSrv";

        void generatePassword(char *out) {
            for (size_t i = 0; i < 8; i++) {
                out[i] = static_cast<char>('a' + esp_random() % 26U);
            }
            for (size_t i = 8; i < 12; i++) {
                out[i] = static_cast<char>('0' + esp_random() % 10U);
            }
            out[12] = '\0';
        }
    } // namespace

    WebServerService::WebServerService(ConfigStore &store, QueueHandle_t appEventQueue)
        : store(store), appEventQueue(appEventQueue), session(store), webOta(), server(80),
          eventStream(nullptr), dnsServer(nullptr), clearMatrixCallback(nullptr),
          wifiService(nullptr), ipv6Text{}, mdnsText{}, apActive(false), apName{}, apPassword{},
          stateJson{}, running(false), lastStreamMs(0) {}

    bool WebServerService::isRunning() const {
        return running;
    }

    bool WebServerService::isApActive() const {
        return apActive.load();
    }

    size_t WebServerService::sseClients() const {
        return eventStream != nullptr ? eventStream->count() : 0;
    }

    bool WebServerService::uploadRunning() const {
        return webOta.running();
    }

    uint8_t WebServerService::uploadProgress() const {
        return webOta.progress();
    }

    int WebServerService::uploadError() const {
        return webOta.error();
    }

    void WebServerService::generateApCredentials() {
        uint8_t mac[6];
        esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
        snprintf(apName, sizeof(apName), "FDS185-%02X%02X%02X", mac[3], mac[4], mac[5]);
        generatePassword(apPassword);
        ESP_LOGI(TAG, "Config AP: ssid=%s password=%s", apName, apPassword);
    }

    bool WebServerService::begin() {
        if (running) {
            return true;
        }
        generateApCredentials();
        updateNetworkInfo();
        registerRoutes();

        eventStream = std::make_unique<AsyncEventSource>("/api/stream");
        eventStream->onConnect([this](AsyncEventSourceClient *client) {
            client->send(stateJson, "state", millis(), 1000);
        });
        server.addHandler(eventStream.get());

        buildStateJson();
        server.begin();
        running = true;
        ESP_LOGI(TAG, "Web server started on port 80");
        return true;
    }

    void WebServerService::end() {
        if (!running) {
            return;
        }
        stopConfigAp();
        server.end();
        eventStream.reset();
        running = false;
        ESP_LOGI(TAG, "Web server stopped");
    }

    bool WebServerService::startConfigAp() {
        if (apActive.load()) {
            return true;
        }
        WiFi.disconnect(false);
        WiFi.mode(WIFI_AP);
        if (!WiFi.softAP(apName, apPassword)) {
            WiFi.mode(WIFI_STA);
            ESP_LOGE(TAG, "Failed to start AP '%s'", apName);
            return false;
        }
        dnsServer = std::make_unique<DNSServer>();
        dnsServer->start(53, "*", WiFi.softAPIP());

        apActive.store(true);
        digitalWrite(LED_PCB, HIGH);
        ESP_LOGI(TAG, "AP started: %s / %s", apName, WiFi.softAPIP().toString().c_str());
        buildStateJson();
        return true;
    }

    void WebServerService::stopConfigAp() {
        if (!apActive.load()) {
            return;
        }
        apActive.store(false);
        if (dnsServer != nullptr) {
            dnsServer->stop();
            dnsServer.reset();
        }
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        WiFi.reconnect();
        digitalWrite(LED_PCB, LOW);
        buildStateJson();
        ESP_LOGI(TAG, "Config AP stopped");
    }

    void WebServerService::updateNetworkInfo() {
        if (wifiService == nullptr) {
            ipv6Text[0] = '\0';
            mdnsText[0] = '\0';
            return;
        }
        snprintf(ipv6Text, sizeof(ipv6Text), "%s", wifiService->getIpv6Address());
        snprintf(mdnsText, sizeof(mdnsText), "%s", wifiService->getMdnsName());
    }

    void WebServerService::buildStateJson() {
        updateNetworkInfo();
        buildStatusJson(store, session, webOta, apActive, apPassword, ipv6Text, mdnsText, stateJson,
                        sizeof(stateJson));
    }

    void WebServerService::broadcastState() {
        if (eventStream != nullptr) {
            eventStream->send(stateJson, "state", millis(), 1000);
        }
    }

    void WebServerService::loop() {
        webOta.loop();
        if (apActive.load() && dnsServer != nullptr) {
            dnsServer->processNextRequest();
        }
        if (millis() - lastStreamMs >= 1000UL) {
            lastStreamMs = millis();
            buildStateJson();
            broadcastState();
        }
    }

    void WebServerService::registerCommands(cli::SerialCli &cli) {
        auto cmdWeb = [this](int argc, char **argv) {
            (void)argc;
            (void)argv;
            char ip[16];
            snprintf(ip, sizeof(ip), "%s",
                     (apActive.load() ? WiFi.softAPIP() : WiFi.localIP()).toString().c_str());
            Serial.printf("web: %s on port 80 tcp=%d\r\n", running ? "running" : "stopped",
                          static_cast<int>(server.state()));
            Serial.printf("ap:  %s (%s)\r\n", apActive.load() ? "active" : "inactive", apName);
            Serial.printf("ip:  %s\r\n", ip);
            updateNetworkInfo();
            Serial.printf("ip6: %s\r\n", ipv6Text[0] == '\0' ? "none" : ipv6Text);
            Serial.printf("mdns: %s\r\n", mdnsText[0] == '\0' ? "inactive" : mdnsText);
            Serial.printf("sse: %u client(s)\r\n", static_cast<unsigned>(sseClients()));
            Serial.printf("password: %s\r\n", session.passwordConfigured() ? "set" : "none");
            if (webOta.running()) {
                Serial.printf("upload: %u%%\r\n", static_cast<unsigned>(webOta.progress()));
            } else if (webOta.error() != 0) {
                Serial.printf("upload: error %d\r\n", webOta.error());
            } else {
                Serial.println(F("upload: idle"));
            }
        };
        cli.registerCommand({"web", cmdWeb, "Web server, config AP and upload state"});

        auto cmdAp = [this](int argc, char **argv) {
            const char *sub = argc >= 2 ? argv[1] : "";
            if (strcmp(sub, "start") == 0) {
                Serial.printf("ap: %s\r\n", startConfigAp() ? "started" : "start failed");
                return;
            }
            if (strcmp(sub, "stop") == 0) {
                stopConfigAp();
                Serial.println(F("ap: stopped"));
                return;
            }
            Serial.printf("ap: %s (%s) password=%s\r\n", apActive.load() ? "running" : "stopped",
                          apName, apPassword);
        };
        cli.registerCommand({"ap", cmdAp, "Config AP; 'ap start' or 'ap stop'"});
    }

    static void sendGzip(AsyncWebServerRequest *request, const uint8_t *data, size_t len,
                         const char *contentType) {
        AsyncWebServerResponse *response = request->beginResponse(200, contentType, data, len);
        response->addHeader("Content-Encoding", "gzip");
        response->addHeader("Cache-Control", "no-cache");
        response->addHeader("X-Content-Type-Options", "nosniff");
        response->addHeader("Content-Security-Policy",
                            "default-src 'self'; style-src 'self'; script-src 'self'; connect-src 'self'");
        request->send(response);
    }

    void WebServerService::registerRoutes() {
        server.onNotFound([this](AsyncWebServerRequest *request) {
            if (request->method() == HTTP_GET && apActive.load()) {
                request->redirect("http://" + WiFi.softAPIP().toString() + "/");
            } else {
                request->send(404, "application/json", "{\"error\":\"not found\"}");
            }
        });

        server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
            sendGzip(request, WEBUI_HTML, WEBUI_HTML_LEN, WEBUI_HTML_TYPE);
        });
        server.on("/style.css", HTTP_GET, [](AsyncWebServerRequest *request) {
            sendGzip(request, WEBUI_CSS, WEBUI_CSS_LEN, WEBUI_CSS_TYPE);
        });
        server.on("/app.js", HTTP_GET, [](AsyncWebServerRequest *request) {
            sendGzip(request, WEBUI_JS, WEBUI_JS_LEN, WEBUI_JS_TYPE);
        });

        registerApiHandlers(server, appEventQueue, store, session, webOta, apActive, apPassword,
                            ipv6Text, mdnsText, clearMatrixCallback);
    }

} // namespace config

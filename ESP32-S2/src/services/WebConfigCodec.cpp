/**
 * @file WebConfigCodec.cpp
 * @brief JSON serialization and parsing for runtime configuration.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/WebConfigCodec.h"

#include <ArduinoJson.h>

#include <cstring>

namespace config {

    bool parseWifiNetworks(const char *json, WifiNetwork *out, size_t maxCount, size_t *outCount) {
        if (json == nullptr || out == nullptr || outCount == nullptr || maxCount == 0) {
            return false;
        }
        *outCount = 0;

        JsonDocument doc;
        if (deserializeJson(doc, json) != DeserializationError::Ok) {
            return false;
        }
        JsonArray networks = doc["networks"];
        if (networks.isNull()) {
            return false;
        }

        size_t count = 0;
        for (JsonObject obj : networks) {
            if (count >= maxCount) {
                break;
            }
            const char *ssid = obj["ssid"];
            if (ssid == nullptr || ssid[0] == '\0') {
                continue;
            }
            memset(&out[count], 0, sizeof(out[count]));
            strncpy(out[count].ssid, ssid, CFG_MAX_SSID_LEN - 1);
            const char *pass = obj["pass"];
            if (pass != nullptr) {
                strncpy(out[count].pass, pass, CFG_MAX_PASS_LEN - 1);
            }
            count++;
        }
        *outCount = count;
        return true;
    }

    bool wifiNetworksToJson(const WifiNetwork *networks, size_t count, char *out, size_t outSize, bool includePass) {
        if (networks == nullptr || out == nullptr || outSize == 0) {
            return false;
        }
        JsonDocument doc;
        JsonArray array = doc["networks"].to<JsonArray>();
        for (size_t i = 0; i < count; i++) {
            if (networks[i].ssid[0] == '\0') {
                continue;
            }
            JsonObject obj = array.add<JsonObject>();
            obj["ssid"] = networks[i].ssid;
            if (includePass) {
                obj["pass"] = networks[i].pass;
            }
        }
        return serializeJson(doc, out, outSize) > 0;
    }

    bool parseTimeConfig(const char *json, TimeConfig *out) {
        if (json == nullptr || out == nullptr) {
            return false;
        }
        JsonDocument doc;
        if (deserializeJson(doc, json) != DeserializationError::Ok) {
            return false;
        }

        const char *timezone = doc["timezone"];
        if (timezone != nullptr && timezone[0] != '\0') {
            strncpy(out->timezone, timezone, CFG_MAX_TZ_LEN - 1);
        }

        JsonArray servers = doc["servers"];
        size_t index = 0;
        for (const char *server : servers) {
            if (index >= CFG_MAX_NTP_SERVERS) {
                break;
            }
            if (server != nullptr && server[0] != '\0') {
                strncpy(out->ntpServer[index], server, CFG_MAX_TZ_LEN - 1);
                index++;
            }
        }
        return true;
    }

    bool timeConfigToJson(const TimeConfig &time, char *out, size_t outSize) {
        if (out == nullptr || outSize == 0) {
            return false;
        }
        JsonDocument doc;
        doc["timezone"] = time.timezone;
        JsonArray servers = doc["servers"].to<JsonArray>();
        for (size_t i = 0; i < CFG_MAX_NTP_SERVERS; i++) {
            if (time.ntpServer[i][0] != '\0') {
                servers.add(time.ntpServer[i]);
            }
        }
        return serializeJson(doc, out, outSize) > 0;
    }

} // namespace config

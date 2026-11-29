/**
 * @file ConfigStore.cpp
 * @brief Deep module - the single window on all runtime configuration.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/ConfigStore.h"

#include <Preferences.h>
#include <SHA2Builder.h>
#include <esp_mac.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "services/NvsKeys.h"
#include "services/WebConfigCodec.h"

namespace config {

    namespace {

        constexpr const char *DEFAULT_NTP_SERVER = "pool.ntp.org";
        constexpr const char *DEFAULT_TIMEZONE = "UTC0";
        constexpr size_t SALT_LEN = 16;
        constexpr size_t HASH_LEN = 32;

        void bytesToHex(const uint8_t *bytes, size_t size, char *out, size_t outSize) {
            for (size_t i = 0; i < size && (i * 2 + 2) < outSize; i++) {
                snprintf(out + i * 2, 3, "%02x", bytes[i]);
            }
            out[size * 2] = '\0';
        }

        void hexToBytes(const char *hex, uint8_t *out, size_t size) {
            for (size_t i = 0; i < size; i++) {
                char pair[3] = {hex[i * 2], hex[i * 2 + 1], '\0'};
                out[i] = static_cast<uint8_t>(strtoul(pair, nullptr, 16));
            }
        }

        void hashPassword(const char *password, const uint8_t *salt, uint8_t out[HASH_LEN]) {
            SHA2Builder sha(SHA2_256_HASH_SIZE);
            sha.begin();
            sha.add(salt, SALT_LEN);
            sha.add(reinterpret_cast<const uint8_t *>(password), strlen(password));
            sha.calculate();
            sha.getBytes(out);
        }

        bool constantTimeEquals(const uint8_t *a, const uint8_t *b, size_t size) {
            uint8_t diff = 0;
            for (size_t i = 0; i < size; i++) {
                diff |= static_cast<uint8_t>(a[i] ^ b[i]);
            }
            return diff == 0;
        }

    } // namespace

    ConfigStore::ConfigStore()
        : hostname{}, passwordSalt{}, passwordHash{}, sessionToken{}, wifi{}, wifiCount(0), time{} {
        uint8_t mac[6];
        if (esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP) == ESP_OK) {
            snprintf(hostname, sizeof(hostname), "fds185-%02x%02x%02x", mac[3], mac[4], mac[5]);
        } else {
            strncpy(hostname, "fds185", sizeof(hostname) - 1);
        }

        strncpy(time.timezone, DEFAULT_TIMEZONE, CFG_MAX_TZ_LEN - 1);
        strncpy(time.ntpServer[0], DEFAULT_NTP_SERVER, CFG_MAX_TZ_LEN - 1);
    }

    bool ConfigStore::begin() {
        Preferences prefs;
        if (!prefs.begin(fds185::NVS_NAMESPACE, false)) {
            return false;
        }

        const std::string storedHostname = prefs.getString(fds185::NVS_KEY_HOSTNAME, "").c_str();
        if (!storedHostname.empty()) {
            strncpy(hostname, storedHostname.c_str(), sizeof(hostname) - 1);
        }

        const std::string storedSalt = prefs.getString(fds185::NVS_KEY_PASSWORD_SALT, "").c_str();
        const std::string storedHash = prefs.getString(fds185::NVS_KEY_PASSWORD_HASH, "").c_str();
        if (!storedSalt.empty() && !storedHash.empty()) {
            strncpy(passwordSalt, storedSalt.c_str(), sizeof(passwordSalt) - 1);
            strncpy(passwordHash, storedHash.c_str(), sizeof(passwordHash) - 1);
        }

        const std::string storedToken = prefs.getString(fds185::NVS_KEY_SESSION_TOKEN, "").c_str();
        if (!storedToken.empty()) {
            strncpy(sessionToken, storedToken.c_str(), sizeof(sessionToken) - 1);
        }

        const std::string wifiJson = prefs.getString(fds185::NVS_KEY_WIFI_CFG, "").c_str();
        if (!wifiJson.empty()) {
            WifiNetwork loaded[CFG_MAX_WIFI_NETWORKS];
            size_t count = 0;
            if (parseWifiNetworks(wifiJson.c_str(), loaded, CFG_MAX_WIFI_NETWORKS, &count)) {
                for (size_t i = 0; i < count; i++) {
                    wifi[i] = loaded[i];
                }
                wifiCount = count;
            }
        }

        const std::string timeJson = prefs.getString(fds185::NVS_KEY_TIME_CFG, "").c_str();
        if (!timeJson.empty()) {
            parseTimeConfig(timeJson.c_str(), &time);
        }

        prefs.end();
        return true;
    }

    const char *ConfigStore::getHostname() const {
        return hostname;
    }

    bool ConfigStore::setHostname(const char *name) {
        if (name == nullptr || name[0] == '\0' || strlen(name) >= sizeof(hostname)) {
            return false;
        }
        strncpy(hostname, name, sizeof(hostname) - 1);

        Preferences prefs;
        if (!prefs.begin(fds185::NVS_NAMESPACE, false)) {
            return false;
        }
        const bool ok = prefs.putString(fds185::NVS_KEY_HOSTNAME, hostname) > 0;
        prefs.end();
        return ok;
    }

    bool ConfigStore::passwordConfigured() const {
        return passwordHash[0] != '\0';
    }

    bool ConfigStore::verifyDevicePassword(const char *password) const {
        if (!passwordConfigured()) {
            return true;
        }
        if (password == nullptr) {
            return false;
        }
        uint8_t salt[SALT_LEN];
        uint8_t expected[HASH_LEN];
        uint8_t actual[HASH_LEN];
        hexToBytes(passwordSalt, salt, sizeof(salt));
        hexToBytes(passwordHash, expected, sizeof(expected));
        hashPassword(password, salt, actual);
        return constantTimeEquals(actual, expected, sizeof(actual));
    }

    bool ConfigStore::setDevicePassword(const char *password) {
        if (password == nullptr || strlen(password) >= 128) {
            return false;
        }
        uint8_t salt[SALT_LEN];
        uint8_t hash[HASH_LEN];
        for (size_t i = 0; i < SALT_LEN; i++) {
            salt[i] = static_cast<uint8_t>(esp_random());
        }
        hashPassword(password, salt, hash);
        bytesToHex(salt, sizeof(salt), passwordSalt, sizeof(passwordSalt));
        bytesToHex(hash, sizeof(hash), passwordHash, sizeof(passwordHash));

        Preferences prefs;
        if (!prefs.begin(fds185::NVS_NAMESPACE, false)) {
            return false;
        }
        const bool ok = prefs.putString(fds185::NVS_KEY_PASSWORD_SALT, passwordSalt) > 0 &&
                        prefs.putString(fds185::NVS_KEY_PASSWORD_HASH, passwordHash) > 0;
        prefs.end();
        return ok;
    }

    const char *ConfigStore::getSessionToken() const {
        return sessionToken;
    }

    bool ConfigStore::setSessionToken(const char *token) {
        if (token == nullptr || strlen(token) >= sizeof(sessionToken)) {
            return false;
        }
        strncpy(sessionToken, token, sizeof(sessionToken) - 1);

        Preferences prefs;
        if (!prefs.begin(fds185::NVS_NAMESPACE, false)) {
            return false;
        }
        const bool ok = prefs.putString(fds185::NVS_KEY_SESSION_TOKEN, sessionToken) > 0;
        prefs.end();
        return ok;
    }

    size_t ConfigStore::getWifiNetworkCount() const {
        return wifiCount;
    }

    const WifiNetwork &ConfigStore::getWifiNetwork(size_t index) const {
        return wifi[index];
    }

    bool ConfigStore::setWifiNetworks(const WifiNetwork *networks, size_t count) {
        if (networks == nullptr || count > CFG_MAX_WIFI_NETWORKS) {
            return false;
        }
        char json[2048];
        if (!wifiNetworksToJson(networks, count, json, sizeof(json), true)) {
            return false;
        }

        Preferences prefs;
        if (!prefs.begin(fds185::NVS_NAMESPACE, false)) {
            return false;
        }
        const bool ok = prefs.putString(fds185::NVS_KEY_WIFI_CFG, json) > 0;
        prefs.end();
        if (!ok) {
            return false;
        }

        memset(wifi, 0, sizeof(wifi));
        for (size_t i = 0; i < count; i++) {
            wifi[i] = networks[i];
        }
        wifiCount = count;
        return true;
    }

    const TimeConfig &ConfigStore::getTimeConfig() const {
        return time;
    }

    bool ConfigStore::setTimeConfig(const TimeConfig &newTime) {
        char json[512];
        if (!timeConfigToJson(newTime, json, sizeof(json))) {
            return false;
        }

        Preferences prefs;
        if (!prefs.begin(fds185::NVS_NAMESPACE, false)) {
            return false;
        }
        const bool ok = prefs.putString(fds185::NVS_KEY_TIME_CFG, json) > 0;
        prefs.end();
        if (ok) {
            time = newTime;
        }
        return ok;
    }

    bool ConfigStore::factoryReset() {
        Preferences prefs;
        if (!prefs.begin(fds185::NVS_NAMESPACE, false)) {
            return false;
        }
        const bool ok = prefs.clear();
        prefs.end();
        return ok;
    }

    void ConfigStore::registerCommands(cli::SerialCli &cli) {
        auto cmdConfig = [this](int argc, char **argv) {
            const char *sub = argc >= 2 ? argv[1] : "status";
            if (strcmp(sub, "status") == 0) {
                Serial.printf("hostname: %s\r\n", hostname);
                Serial.printf("password: %s\r\n", passwordConfigured() ? "set" : "unset");
                Serial.printf("wifi networks: %u\r\n", static_cast<unsigned>(wifiCount));
                for (size_t i = 0; i < wifiCount; i++) {
                    Serial.printf("  [%u] '%s'\r\n", static_cast<unsigned>(i), wifi[i].ssid);
                }
                Serial.printf("timezone: %s\r\n", time.timezone);
                return;
            }
            if (strcmp(sub, "hostname") == 0 && argc >= 3) {
                Serial.printf("config hostname: %s\r\n", setHostname(argv[2]) ? "ok" : "failed");
                return;
            }
            if (strcmp(sub, "password") == 0) {
                if (argc >= 3) {
                    Serial.printf("config password: %s\r\n",
                                  setDevicePassword(argv[2]) ? "ok" : "failed");
                    return;
                }
                Serial.printf("config password: %s\r\n", passwordConfigured() ? "set" : "unset");
                return;
            }
            if (strcmp(sub, "reset") == 0 && argc >= 3 && strcmp(argv[2], "yes-really") == 0) {
                Serial.printf("config reset: %s\r\n", factoryReset() ? "ok" : "failed");
                return;
            }
            Serial.println(F("usage: config status|hostname <name>|password [pass]|reset yes-really"));
        };
        cli.registerCommand({"config", cmdConfig, "Runtime configuration"});
    }

} // namespace config

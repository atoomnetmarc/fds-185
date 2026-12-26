/**
 * @file ConfigStore.cpp
 * @brief fds-185 adapter over the ConfigStore library.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/ConfigStore.h"

#include <esp32/PreferencesStorage.h>

#include <SHA2Builder.h>
#include <esp_mac.h>

#include <cstdio>
#include <cstring>

#include "services/NvsKeys.h"

namespace config {
    namespace {
        constexpr size_t SALT_LEN = 16;
        constexpr size_t HASH_LEN = 32;

        esp32::PreferencesStorage &preferencesStorage() {
            static esp32::PreferencesStorage instance(fds185::NVS_NAMESPACE);
            return instance;
        }

        void bytesToHex(const uint8_t *bytes, size_t size, char *out, size_t outSize) {
            for (size_t i = 0; i < size && (i * 2 + 2) < outSize; ++i) {
                std::snprintf(out + i * 2, 3, "%02x", bytes[i]);
            }
            out[size * 2] = '\0';
        }

        void hexToBytes(const char *hex, uint8_t *out, size_t size) {
            for (size_t i = 0; i < size; ++i) {
                char pair[3] = {hex[i * 2], hex[i * 2 + 1], '\0'};
                out[i] = static_cast<uint8_t>(strtoul(pair, nullptr, 16));
            }
        }

        void hashPassword(const char *password, const uint8_t *salt, uint8_t out[HASH_LEN]) {
            SHA2Builder sha(SHA2_256_HASH_SIZE);
            sha.begin();
            sha.add(salt, SALT_LEN);
            sha.add(reinterpret_cast<const uint8_t *>(password), std::strlen(password));
            sha.calculate();
            sha.getBytes(out);
        }

        bool constantTimeEquals(const uint8_t *a, const uint8_t *b, size_t size) {
            uint8_t diff = 0;
            for (size_t i = 0; i < size; ++i) {
                diff |= static_cast<uint8_t>(a[i] ^ b[i]);
            }
            return diff == 0;
        }
    }

    Storage &storage() {
        return preferencesStorage();
    }

    bool openConfigStorage() {
        return preferencesStorage().begin();
    }

    void applyDefaults(ConfigStore &store) {
        if (store.hostname()[0] == '\0') {
            uint8_t mac[6];
            char name[33];
            if (esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP) == ESP_OK) {
                std::snprintf(name, sizeof(name), "fds185-%02x%02x%02x", mac[3], mac[4], mac[5]);
            } else {
                std::strncpy(name, "fds185", sizeof(name) - 1);
            }
            store.setHostname(name);
        }

        if (store.timeConfig().timezone[0] == '\0') {
            TimeConfig time = {};
            std::strncpy(time.timezone, "UTC0", sizeof(time.timezone) - 1);
            std::strncpy(time.ntpServer[0], "pool.ntp.org", sizeof(time.ntpServer[0]) - 1);
            store.setTimeConfig(time);
        }
    }

    bool verifyDevicePassword(const ConfigStore &store, const char *password) {
        if (!store.passwordConfigured()) {
            return true;
        }
        if (password == nullptr) {
            return false;
        }

        uint8_t salt[SALT_LEN];
        uint8_t expected[HASH_LEN];
        uint8_t actual[HASH_LEN];
        hexToBytes(store.passwordHash(), salt, sizeof(salt));
        hexToBytes(store.passwordHash() + SALT_LEN * 2, expected, sizeof(expected));
        hashPassword(password, salt, actual);
        return constantTimeEquals(actual, expected, sizeof(actual));
    }

    bool setDevicePassword(ConfigStore &store, const char *password) {
        if (password == nullptr || std::strlen(password) >= 128) {
            return false;
        }

        uint8_t salt[SALT_LEN];
        uint8_t hash[HASH_LEN];
        for (size_t i = 0; i < SALT_LEN; ++i) {
            salt[i] = static_cast<uint8_t>(esp_random());
        }
        hashPassword(password, salt, hash);

        char combined[(SALT_LEN + HASH_LEN) * 2 + 1];
        bytesToHex(salt, SALT_LEN, combined, sizeof(combined));
        bytesToHex(hash, HASH_LEN, combined + SALT_LEN * 2, sizeof(combined) - SALT_LEN * 2);
        store.setSessionToken("");
        return store.setPasswordHash(combined);
    }

    void registerDeviceConfigCommands(cli::SerialCli &cli, ConfigStore &store) {
        auto cmdConfig = [&store](int argc, char **argv) {
            const char *sub = argc >= 2 ? argv[1] : "status";
            if (std::strcmp(sub, "status") == 0) {
                Serial.printf("hostname: %s\r\n", store.hostname());
                Serial.printf("password: %s\r\n", store.passwordConfigured() ? "set" : "unset");
                Serial.printf("wifi networks: %u\r\n", static_cast<unsigned>(store.wifiNetworkCount()));
                for (size_t i = 0; i < store.wifiNetworkCount(); ++i) {
                    Serial.printf("  [%u] '%s'\r\n", static_cast<unsigned>(i), store.wifiNetwork(i).ssid);
                }
                Serial.printf("timezone: %s\r\n", store.timeConfig().timezone);
                return;
            }
            if (std::strcmp(sub, "hostname") == 0 && argc >= 3) {
                Serial.printf("config hostname: %s\r\n", store.setHostname(argv[2]) ? "ok" : "failed");
                return;
            }
            if (std::strcmp(sub, "password") == 0) {
                if (argc >= 3) {
                    Serial.printf("config password: %s\r\n", setDevicePassword(store, argv[2]) ? "ok" : "failed");
                    return;
                }
                Serial.printf("config password: %s\r\n", store.passwordConfigured() ? "set" : "unset");
                return;
            }
            if (std::strcmp(sub, "reset") == 0 && argc >= 3 && std::strcmp(argv[2], "yes-really") == 0) {
                Serial.printf("config reset: %s\r\n", store.factoryReset() ? "ok" : "failed");
                return;
            }
            Serial.println(F("usage: config status|hostname <name>|password [pass]|reset yes-really"));
        };
        cli.registerCommand({"config", cmdConfig, "Runtime configuration"});
    }
}

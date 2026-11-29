/**
 * @file WebSession.h
 * @brief Guards web UI writes with the stored device password.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

#include <cstddef>

#include "services/ConfigStore.h"

namespace config {

    /**
     * @brief A request is unlocked when the config AP is active, when no
     * password is configured, or when it carries a valid session cookie.
     */
    class WebSession {
    public:
        explicit WebSession(ConfigStore &store);

        bool isUnlocked(AsyncWebServerRequest *request, bool apActive) const;
        bool login(AsyncWebServerRequest *request, const char *password);
        void logout(AsyncWebServerRequest *request) const;
        bool regenerate(AsyncWebServerRequest *request, char *out, size_t outSize);
        bool passwordConfigured() const;
        void rotate();

    private:
        static constexpr size_t TOKEN_LEN = 32;
        static constexpr const char *COOKIE_NAME = "fds185_session";

        bool cookieToken(AsyncWebServerRequest *request, char *out, size_t outSize) const;
        static bool tokenMatches(const char *candidate, const char *token);
        static void addCookie(AsyncWebServerResponse *response, const char *value, bool expire);
        static void generateToken(char *out);
        static void generatePassword(char *out);

        ConfigStore &store;
        char token[TOKEN_LEN + 1];
        bool tokenValid;
    };

} // namespace config

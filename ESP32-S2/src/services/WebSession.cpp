/**
 * @file WebSession.cpp
 * @brief Guards web UI writes with the stored device password.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "services/WebSession.h"

#include <esp_system.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace config {

    WebSession::WebSession(ConfigStore &store)
        : store(store), token{}, tokenValid(false) {
        const char *stored = store.getSessionToken();
        if (stored != nullptr && stored[0] != '\0') {
            strncpy(token, stored, TOKEN_LEN);
            token[TOKEN_LEN] = '\0';
            tokenValid = true;
        }
    }

    bool WebSession::passwordConfigured() const {
        return store.passwordConfigured();
    }

    void WebSession::generateToken(char *out) {
        for (size_t i = 0; i < TOKEN_LEN; i += 8) {
            snprintf(out + i, TOKEN_LEN + 1 - i, "%08x",
                     static_cast<unsigned int>(esp_random()));
        }
    }

    void WebSession::generatePassword(char *out) {
        for (size_t i = 0; i < 8; i++) {
            out[i] = static_cast<char>('a' + esp_random() % 26U);
        }
        for (size_t i = 8; i < 12; i++) {
            out[i] = static_cast<char>('0' + esp_random() % 10U);
        }
        out[12] = '\0';
    }

    void WebSession::rotate() {
        generateToken(token);
        store.setSessionToken(token);
        tokenValid = true;
    }

    bool WebSession::tokenMatches(const char *candidate, const char *expected) {
        if (candidate == nullptr || strlen(candidate) != TOKEN_LEN) {
            return false;
        }
        unsigned char diff = 0;
        for (size_t i = 0; i < TOKEN_LEN; i++) {
            diff |= static_cast<unsigned char>(candidate[i] ^ expected[i]);
        }
        return diff == 0;
    }

    bool WebSession::cookieToken(AsyncWebServerRequest *request, char *out, size_t outSize) const {
        const AsyncWebHeader *header = request->getHeader("Cookie");
        if (header == nullptr) {
            return false;
        }

        const std::string cookies = header->value().c_str();
        size_t start = cookies.find(COOKIE_NAME);
        while (start != std::string::npos) {
            const bool atStart = start == 0 || cookies[start - 1] == ';' || cookies[start - 1] == ' ';
            const size_t after = start + strlen(COOKIE_NAME);
            const bool hasEquals = after < cookies.length() && cookies[after] == '=';
            if (atStart && hasEquals) {
                break;
            }
            start = cookies.find(COOKIE_NAME, start + 1);
        }
        if (start == std::string::npos) {
            return false;
        }

        start += strlen(COOKIE_NAME) + 1;
        const size_t end = cookies.find(';', start);
        std::string value = cookies.substr(start, end == std::string::npos ? cookies.length() - start : end - start);
        const size_t first = value.find_first_not_of(" \t");
        const size_t last = value.find_last_not_of(" \t");
        if (first == std::string::npos) {
            return false;
        }
        value = value.substr(first, last - first + 1);
        if (value.empty() || value.length() >= outSize) {
            return false;
        }
        snprintf(out, outSize, "%s", value.c_str());
        return true;
    }

    void WebSession::addCookie(AsyncWebServerResponse *response, const char *value, bool expire) {
        std::string header = std::string(COOKIE_NAME) + "=" + value + "; Path=/; HttpOnly; SameSite=Strict";
        if (expire) {
            header += "; Max-Age=0";
        }
        response->addHeader("Set-Cookie", header.c_str());
    }

    bool WebSession::isUnlocked(AsyncWebServerRequest *request, bool apActive) const {
        if (apActive || !passwordConfigured()) {
            return true;
        }
        char candidate[TOKEN_LEN + 1];
        if (!tokenValid || !cookieToken(request, candidate, sizeof(candidate))) {
            return false;
        }
        return tokenMatches(candidate, token);
    }

    bool WebSession::login(AsyncWebServerRequest *request, const char *password) {
        if (!store.verifyDevicePassword(password)) {
            return false;
        }
        if (!tokenValid) {
            rotate();
        }
        AsyncWebServerResponse *response =
            request->beginResponse(200, "application/json", "{\"ok\":true}");
        addCookie(response, token, false);
        request->send(response);
        return true;
    }

    void WebSession::logout(AsyncWebServerRequest *request) const {
        AsyncWebServerResponse *response =
            request->beginResponse(200, "application/json", "{\"ok\":true}");
        addCookie(response, "", true);
        request->send(response);
    }

    bool WebSession::regenerate(AsyncWebServerRequest *request, char *out, size_t outSize) {
        (void)request;
        if (out == nullptr || outSize < 13) {
            return false;
        }
        char password[13];
        generatePassword(password);
        if (!store.setDevicePassword(password)) {
            return false;
        }
        rotate();
        snprintf(out, outSize, "%s", password);
        return true;
    }

} // namespace config

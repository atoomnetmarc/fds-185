/**
 * @file WebApiHandlers.h
 * @brief REST route registration for the port-80 server.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <ESPAsyncWebServer.h>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <atomic>
#include <cstddef>

namespace config {

    class ConfigStore;
    class WebSession;
    class WebOta;

    using ClearMatrixCallback = void (*)();

    /**
     * @brief Read routes are always available. Write routes require an
     * unlocked session; the config AP unlocks writes without a cookie.
     */
    void registerApiHandlers(AsyncWebServer &server, QueueHandle_t appEventQueue,
                             ConfigStore &store, WebSession &session, WebOta &webOta,
                             const std::atomic<bool> &apActive, const char *apPassword,
                             const char *ipv6, const char *mdns,
                             ClearMatrixCallback clearMatrix = nullptr);

    /**
     * @brief Build the JSON state message shared by /api/status and SSE.
     *
     * Both are public. The AP password is included only while the config AP
     * is active, because every session is unlocked then.
     */
    void buildStatusJson(ConfigStore &store, WebSession &session, WebOta &webOta,
                         const std::atomic<bool> &apActive, const char *apPassword,
                         const char *ipv6, const char *mdns, char *out, size_t outSize);

} // namespace config

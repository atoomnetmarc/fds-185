/**
 * @file main.cpp
 * @brief Host-side tests for the pure firmware modules.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include <cassert>
#include <cstdio>
#include <cstring>

#include "hardware/MatrixGeometry.h"
#include "services/JsonEscape.h"
#include "services/WebConfigCodec.h"

namespace {

    void testMatrixGeometry() {
        static_assert(matrix::SIZE == 480, "Unexpected matrix size");
        static_assert(matrix::SHIFT_ROW_SIZE == 30, "Unexpected shift row size");

        static_assert(matrix::byteAddress(0, 0) == 479, "Unexpected byte address");
        static_assert(matrix::byteAddress(47, 79) == 0, "Unexpected byte address");
        static_assert(matrix::byteAddress(0, 79) == 5, "Unexpected byte address");
        static_assert(matrix::byteAddress(47, 0) == 474, "Unexpected byte address");

        static_assert(matrix::countBits(0x00) == 0, "Unexpected bit count");
        static_assert(matrix::countBits(0xFF) == 8, "Unexpected bit count");
        static_assert(matrix::countBits(0x0A) == 2, "Unexpected bit count");
    }

    void testJsonEscape() {
        char out[64];
        const char *src = "a\"b\\c\nd";
        const size_t len = config::escapeJson(src, out, sizeof(out));
        assert(len == strlen(out));
        assert(strcmp(out, "a\\\"b\\\\c\\nd") == 0);

        assert(config::escapeJson("plain", out, sizeof(out)) == 5);
        assert(strcmp(out, "plain") == 0);
    }

    void testWifiCodec() {
        const char *json =
            "{\"networks\":[{\"ssid\":\"home\",\"pass\":\"secret\"},"
            "{\"ssid\":\"work\",\"pass\":\"pw\"}]}";
        config::WifiNetwork networks[config::CFG_MAX_WIFI_NETWORKS];
        size_t count = 0;
        assert(config::parseWifiNetworks(json, networks, config::CFG_MAX_WIFI_NETWORKS, &count));
        assert(count == 2);
        assert(strcmp(networks[0].ssid, "home") == 0);
        assert(strcmp(networks[0].pass, "secret") == 0);
        assert(strcmp(networks[1].ssid, "work") == 0);

        char out[2048];
        assert(config::wifiNetworksToJson(networks, count, out, sizeof(out), true));
        assert(strstr(out, "\"home\"") != nullptr);
        assert(strstr(out, "\"secret\"") != nullptr);

        assert(config::wifiNetworksToJson(networks, count, out, sizeof(out), false));
        assert(strstr(out, "\"secret\"") == nullptr);
    }

    void testTimeCodec() {
        config::TimeConfig time = {};
        strcpy(time.timezone, "UTC0");
        const char *json = "{\"timezone\":\"CET-1CEST\",\"servers\":[\"pool.ntp.org\",\"time.nist.gov\"]}";
        assert(config::parseTimeConfig(json, &time));
        assert(strcmp(time.timezone, "CET-1CEST") == 0);
        assert(strcmp(time.ntpServer[0], "pool.ntp.org") == 0);
        assert(strcmp(time.ntpServer[1], "time.nist.gov") == 0);

        char out[512];
        assert(config::timeConfigToJson(time, out, sizeof(out)));
        assert(strstr(out, "\"CET-1CEST\"") != nullptr);
        assert(strstr(out, "\"pool.ntp.org\"") != nullptr);
    }

} // namespace

int main() {
    testMatrixGeometry();
    testJsonEscape();
    testWifiCodec();
    testTimeCodec();
    std::printf("native tests: all passed\n");
    return 0;
}

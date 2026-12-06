// SPDX-License-Identifier: AGPL-3.0-or-later
#include <stdio.h>
#include <string.h>

#include "../bridge/status.h"

static status_shared_t sh;

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "idle";
    status_view_t v = { .version = "0.5.0+test", .uptime_s = 812, .now_us = 100000000ull };
    if (!strcmp(mode, "streaming")) {
        atomic_store(&sh.source, SRC_LIVEVIEW);
        atomic_store(&sh.width, 1920);
        atomic_store(&sh.height, 1080);
        atomic_store(&sh.fps, 50);
        atomic_store(&sh.kbit_s, 8120);
        atomic_store(&sh.drops, 3);
        atomic_store(&sh.stale_drops, 2);
        atomic_store(&sh.write_ms_max, 9);
        v.control = 1;
        v.clients = 1;
        v.busy = 1;
        status_wifi_store(&sh, "{\"link\":\"wifi\",\"mode\":\"ap\",\"band\":\"2.4\",\"channel\":6,\"rssi_dbm\":-52,\"link_mbps\":72,\"signal_error\":null}\n", 99000000ull);
    } else if (!strcmp(mode, "stale")) {
        status_wifi_store(&sh, "{\"mode\":\"join\",\"rssi_dbm\":-40}", 90000000ull);
    } else if (!strcmp(mode, "badwifi")) {
        status_wifi_store(&sh, "not json", 99000000ull);
        status_wifi_store(&sh, "{\"a\":\"\x01\"}", 99000000ull);
    }
    char out[2048];
    size_t n = status_json(out, sizeof out, &sh, &v);
    if (!n) return 1;
    puts(out);
    printf("%d %d\n", status_source_index("liveview"), status_source_index("nope"));
    return 0;
}

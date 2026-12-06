// SPDX-License-Identifier: AGPL-3.0-or-later
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../bridge/status.h"

static status_shared_t sh;

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "idle";
    if (!strcmp(mode, "reexec")) {
        /* bridge_exec_self: prints the pid before the exec, the pid after it and the process name after it */
        const char *was = getenv("STATUS_REEXEC_PID");
        if (!was) {
            char pid[16];
            snprintf(pid, sizeof pid, "%d", (int)getpid());
            setenv("STATUS_REEXEC_PID", pid, 1);
            bridge_exec_self(argv);
            return 1;
        }
        char comm[32] = "";
        FILE *f = fopen("/proc/self/comm", "r");
        if (f && !fgets(comm, sizeof comm, f)) comm[0] = 0;
        if (f) fclose(f);
        printf("%s %d %s", was, (int)getpid(), comm);
        return 0;
    }
    status_view_t v = { .version = "0.5.0+test", .uptime_s = 812, .idle_source = SRC_LIVEVIEW, .now_us = 100000000ull };
    char trace[64] = "";
    if (!strcmp(mode, "streaming")) {
        atomic_store(&sh.source, SRC_HEVC);
        atomic_store(&sh.width, 1920);
        atomic_store(&sh.height, 1080);
        atomic_store(&sh.fps, 50);
        atomic_store(&sh.kbit_s, 8120);
        atomic_store(&sh.target_kbit_s, 8000);
        atomic_store(&sh.drops, 3);
        atomic_store(&sh.stale_drops, 2);
        atomic_store(&sh.write_ms_max, 9);
        atomic_store(&sh.source_fps, 50);
        v.enc_fps = 30;
        v.enc_mbit = 8;
        v.control = 1;
        v.clients = 1;
        v.busy = 1;
        v.https_port = 47803;
        status_wifi_store(&sh, "{\"link\":\"wifi\",\"mode\":\"ap\",\"band\":\"2.4\",\"channel\":6,\"rssi_dbm\":-52,\"link_mbps\":72,\"signal_error\":null}\n", 99000000ull);
    } else if (!strcmp(mode, "stale")) {
        status_wifi_store(&sh, "{\"mode\":\"join\",\"rssi_dbm\":-40}", 90000000ull);
        v.idle_source = SRC_HEVC;
        v.idle_target_kbit_s = 8000;
    } else if (!strcmp(mode, "badwifi")) {
        status_wifi_store(&sh, "not json", 99000000ull);
        status_wifi_store(&sh, "{\"a\":\"\x01\"}", 99000000ull);
    } else if (!strcmp(mode, "fallback")) {
        /* a session that closed its encoder in order, another session's death, then a death with the encoder open */
        v.idle_source = SRC_HEVC;
        status_enc_opened(&sh, 100);
        int other = status_enc_reaped(&sh, 101);
        int before = status_source_for(&sh, SRC_HEVC);
        status_enc_closed(&sh, 100);
        int orderly = status_enc_reaped(&sh, 100);
        status_enc_opened(&sh, 200);
        status_enc_closed(&sh, 100);
        int died = status_enc_reaped(&sh, 200);
        int again = status_enc_reaped(&sh, 200);
        snprintf(trace, sizeof trace, "%d %d %d %d %d %d %d", other, before, orderly, died, again,
                 status_source_for(&sh, SRC_HEVC), status_source_for(&sh, SRC_LIVEVIEW));
    } else if (!strcmp(mode, "pause")) {
        snprintf(trace, sizeof trace, "%d %d %d %d", source_paused(0, 5000000), source_paused(1000000, 1500000),
                 source_paused(1000000, 2000001), source_paused(2000000, 1000000));
    } else if (!strcmp(mode, "judge")) {
        /* 4 Mbit/s at 50 fps: 10 kB a frame. Healthy 14 kB key frame; the bad state's 432 kB one; 2 s at 48 of 50;
         * 2 s at 34 for 128 offered; a source that offered only 20 (a sleeping screen) and 19 came out; too early */
        snprintf(trace, sizeof trace, "%d %d %d %d %d %d %d %d %d %d", enc_judge(4000, 50, 13870, 3, 3, 100000),
                 enc_judge(4000, 50, 432141, 1, 3, 100000), enc_judge(4000, 50, 13870, 96, 100, 2000000),
                 enc_judge(4000, 50, 13870, 34, 128, 2000000), enc_judge(4000, 50, 13870, 19, 20, 2000000),
                 enc_judge(20000, 50, 432141, 1, 3, 100000), bridge_reexec_due(ENC_FAIL_SLOW, 0, 0, BRIDGE_REEXEC_MAX),
                 bridge_reexec_due(ENC_FAIL_DIED, 1, 0, BRIDGE_REEXEC_MAX), bridge_reexec_due(ENC_FAIL_DIED, 0, 2, BRIDGE_REEXEC_MAX),
                 bridge_reexec_due(ENC_FAIL_NONE, 0, 0, BRIDGE_REEXEC_MAX));
        status_enc_slow(&sh);
    }
    char out[2048];
    size_t n = status_json(out, sizeof out, &sh, &v);
    if (!n) return 1;
    puts(out);
    printf("%d %d %d\n", status_source_index("liveview"), status_source_index("hevc"), status_source_index("nope"));
    if (trace[0]) puts(trace);
    return 0;
}

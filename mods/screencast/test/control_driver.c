// SPDX-License-Identifier: AGPL-3.0-or-later
/* control.c and the POST /control route, printed for test/control.test.ts */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../bridge/cast_config.h"
#include "../bridge/control.h"
#include "../bridge/http.h"

static void parse(const char *line) {
    char req[256], why[160] = "";
    snprintf(req, sizeof req, "%s HTTP/1.1\r\nHost: x\r\nContent-Length: 0\r\n\r\n", line);
    control_t c;
    http_route_t r = HTTP_BAD;
    int done = http_request(req, strlen(req), &r);
    if (done != 1 || r != HTTP_CONTROL) {
        printf("route %d\n", (int)r);
        return;
    }
    if (control_parse(req, strlen(req), &c, why, sizeof why) < 0) printf("refused: %s\n", why);
    else printf("fps %d mbit %d stop %d link_down %d\n", c.want.fps, c.want.mbit, c.stop, c.link_down);
}

int main(int argc, char **argv) {
    if (argc > 2 && !strcmp(argv[1], "parse")) {
        parse(argv[2]);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "config")) {
        cast_cfg_t c;
        cast_config(&c);
        printf("%d %d\n", c.enc_fps, c.enc_mbit);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "listen")) {
        cast_cfg_t c;
        cast_config(&c);
        for (int k = 0; k < CAST_LISTENERS; k++) printf("%s%d", k ? " " : "", cast_listen_port(&c, k));
        printf("\n");
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "effective")) {
        enc_want_t cfg = { 50, 4 }, ov = { 24, -1 };
        enc_want_t e = control_effective(&cfg, &ov);
        printf("%d %d\n", e.fps, e.mbit);
        ov = (enc_want_t){ -1, 12 };
        e = control_effective(&cfg, &ov);
        printf("%d %d\n", e.fps, e.mbit);
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "pace")) {
        /* fps asked, source fps: which of 2 s of source frames (with +-2 ms jitter) are kept */
        int fps = atoi(argv[2]), src = atoi(argv[3]);
        pace_t p;
        int kept_rate = pace_set(&p, fps, src);
        int kept = 0, n = src * 2;
        for (int i = 0; i < n; i++) {
            uint64_t t = 1000000ull + (uint64_t)i * 1000000ull / (uint64_t)src + (uint64_t)((i * 7) % 5) * 1000ull - 2000ull;
            kept += pace_admit(&p, t);
        }
        printf("%d %d\n", kept_rate, kept);
        return 0;
    }
    return 2;
}

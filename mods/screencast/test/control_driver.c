// SPDX-License-Identifier: AGPL-3.0-or-later
/* control.c and the POST /control route, printed for test/control.test.ts */
#include <stdio.h>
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
    else printf("stop %d link_down %d\n", c.stop, c.link_down);
}

int main(int argc, char **argv) {
    if (argc > 2 && !strcmp(argv[1], "parse")) {
        parse(argv[2]);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "listen")) {
        cast_cfg_t c;
        cast_config(&c);
        for (int k = 0; k < CAST_LISTENERS; k++) printf("%s%d", k ? " " : "", cast_listen_port(&c, k));
        printf("\n");
        return 0;
    }
    return 2;
}

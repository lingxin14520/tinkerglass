// SPDX-License-Identifier: AGPL-3.0-or-later
#include "control.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "http.h"

/* the value of key as a number in [lo, hi]: 1, 0 when absent, -1 when malformed or out of range */
static int number(const char *req, size_t n, const char *key, int lo, int hi, int *out) {
    char v[12];
    int q = http_query(req, n, key, v, sizeof v);
    if (q <= 0) return q;
    char *end;
    long x = strtol(v, &end, 10);
    if (*end || x < lo || x > hi) return -1;
    *out = (int)x;
    return 1;
}

int control_parse(const char *req, size_t n, control_t *c, char *why, size_t wn) {
    memset(c, 0, sizeof *c);
    int r;
    if ((r = number(req, n, "stop", 0, 1, &c->stop)) < 0) {
        snprintf(why, wn, "stop must be 1");
        return -1;
    }
    char w[8];
    r = http_query(req, n, "network", w, sizeof w);
    if (r < 0 || (r > 0 && strcmp(w, "down"))) {
        snprintf(why, wn, "network must be down");
        return -1;
    }
    c->link_down = r > 0;
    if (c->link_down && !c->stop) {
        snprintf(why, wn, "network=down only with stop=1");
        return -1;
    }
    if (!c->stop) {
        snprintf(why, wn, "nothing to do: stop=1");
        return -1;
    }
    return 0;
}

// SPDX-License-Identifier: AGPL-3.0-or-later
#include "status.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const char *const SOURCES[SRC_COUNT] = { "liveview" };

const char *status_source_id(int source) { return source >= 0 && source < SRC_COUNT ? SOURCES[source] : SOURCES[0]; }

int status_source_index(const char *id) {
    for (int i = 0; i < SRC_COUNT; i++) if (!strcmp(id, SOURCES[i])) return i;
    return -1;
}

void status_wifi_store(status_shared_t *sh, const char *json, uint64_t now_us) {
    size_t n = strlen(json);
    while (n && (json[n - 1] == '\n' || json[n - 1] == '\r' || json[n - 1] == ' ')) n--;
    if (n < 2 || n >= STATUS_WIFI_MAX || json[0] != '{' || json[n - 1] != '}') return;
    for (size_t i = 0; i < n; i++) if ((unsigned char)json[i] < 0x20 || (unsigned char)json[i] > 0x7e) return;
    int next = 1 - atomic_load(&sh->wifi_idx);
    memcpy(sh->wifi[next], json, n);
    sh->wifi[next][n] = 0;
    atomic_store(&sh->wifi_idx, next);
    atomic_store(&sh->wifi_us, now_us);
}

static int put(char *out, size_t cap, size_t *at, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
static int put(char *out, size_t cap, size_t *at, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int k = vsnprintf(out + *at, cap - *at, fmt, ap);
    va_end(ap);
    if (k < 0 || (size_t)k >= cap - *at) return -1;
    *at += (size_t)k;
    return 0;
}

static void number(char *buf, size_t n, long v) {
    if (v > 0) snprintf(buf, n, "%ld", v);
    else snprintf(buf, n, "null");
}

/* the keys `network signal` prints that the viewer reads, when there is no reading */
static const char NO_WIFI[] = "{\"link\":null,\"mode\":null,\"band\":null,\"channel\":null,\"rssi_dbm\":null,\"link_mbps\":null,"
                              "\"signal_error\":\"no recent reading\"}";

size_t status_json(char *out, size_t cap, status_shared_t *sh, const status_view_t *v) {
    int streaming = v->clients > 0;
    int source = streaming ? atomic_load(&sh->source) : SRC_LIVEVIEW;
    char w[16], h[16], fps[16], kbit[16];
    number(w, sizeof w, streaming ? atomic_load(&sh->width) : 0);
    number(h, sizeof h, streaming ? atomic_load(&sh->height) : 0);
    number(fps, sizeof fps, streaming ? atomic_load(&sh->fps) : 0);
    number(kbit, sizeof kbit, streaming ? (long)atomic_load(&sh->kbit_s) : 0);
    const char *wifi = NO_WIFI;
    char copy[STATUS_WIFI_MAX];
    if (atomic_load(&sh->wifi_us) && v->now_us - atomic_load(&sh->wifi_us) < STATUS_WIFI_FRESH_US) {
        snprintf(copy, sizeof copy, "%s", sh->wifi[atomic_load(&sh->wifi_idx)]);
        if (copy[0] == '{') wifi = copy;
    }
    size_t at = 0;
    int bad = put(out, cap, &at,
        "{\"schema\":%d,\"version\":\"%s\",\"uptime_s\":%u,\"source\":\"%s\",\"sources\":[\"%s\"],"
        "\"codec\":\"h264\",\"width\":%s,\"height\":%s,\"fps\":%s,\"kbit_s\":%s,"
        "\"drops\":%u,\"stale_drops\":%u,\"write_ms_max\":%u,\"clients\":%d,\"busy\":%s,\"wifi\":%s,\"control\":%s}",
        STATUS_SCHEMA, v->version, v->uptime_s, status_source_id(source), SOURCES[0], w, h, fps, kbit,
        streaming ? atomic_load(&sh->drops) : 0u, streaming ? atomic_load(&sh->stale_drops) : 0u,
        streaming ? atomic_load(&sh->write_ms_max) : 0u, v->clients, v->busy ? "true" : "false", wifi,
        v->control ? "true" : "false");
    return bad ? 0 : at;
}

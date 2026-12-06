// SPDX-License-Identifier: AGPL-3.0-or-later
/* GET /status: what the bridge knows about itself, as JSON (fields in README.md, "The control API"). The session
 * processes are forks, so the numbers live in one shared page (status_shared_t) that the streaming process, the
 * link sampler and the answering process all see. */
#ifndef TG_SCREENCAST_STATUS_H
#define TG_SCREENCAST_STATUS_H

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#define STATUS_SCHEMA 1
#define STATUS_WIFI_MAX 768
#define STATUS_WIFI_FRESH_US 6000000ull
#define STATUS_WANTED_US 10000000ull

enum { SRC_LIVEVIEW, SRC_COUNT };

typedef struct {
    atomic_int streaming_pid;
    atomic_int source;          /* SRC_* */
    atomic_int width, height, fps;
    atomic_uint kbit_s;
    atomic_uint drops;
    atomic_uint stale_drops;
    atomic_uint write_ms_max;
    atomic_ullong activity_us;
    atomic_ullong status_us;
    atomic_ullong wifi_us;
    atomic_int wifi_idx;
    atomic_int stop_link;       /* the bridge was stopped with network=down (POST /control, control.h) */
    char peer[16];
    char wifi[2][STATUS_WIFI_MAX];
} status_shared_t;

typedef struct {
    const char *version;
    unsigned uptime_s;
    int busy;
    int clients;
    int control;                        /* POST /control is served (on the HTTP port) */
    uint64_t now_us;
} status_view_t;

const char *status_source_id(int source);
int status_source_index(const char *id);

void status_wifi_store(status_shared_t *sh, const char *json, uint64_t now_us);
size_t status_json(char *out, size_t cap, status_shared_t *sh, const status_view_t *v);

#endif

// SPDX-License-Identifier: AGPL-3.0-or-later
#include "status.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char *const SOURCES[SRC_COUNT] = { "liveview", "hevc" };
static const char *const FALLBACK[] = { [ENC_FAIL_NONE] = "null", [ENC_FAIL_DIED] = "\"enc_failed\"",
                                        [ENC_FAIL_SLOW] = "\"enc_slow\"" };

const char *status_source_id(int source) { return source >= 0 && source < SRC_COUNT ? SOURCES[source] : SOURCES[0]; }

int status_source_index(const char *id) {
    for (int i = 0; i < SRC_COUNT; i++) if (!strcmp(id, SOURCES[i])) return i;
    return -1;
}

void status_enc_opened(status_shared_t *sh, int pid) { atomic_store(&sh->enc_pid, pid); }

void status_enc_closed(status_shared_t *sh, int pid) {
    int expect = pid;
    atomic_compare_exchange_strong(&sh->enc_pid, &expect, 0);
}

int status_enc_reaped(status_shared_t *sh, int pid) {
    int expect = pid;
    if (!pid || !atomic_compare_exchange_strong(&sh->enc_pid, &expect, 0)) return 0;
    atomic_store(&sh->enc_failed, ENC_FAIL_DIED);
    return 1;
}

int status_source_for(status_shared_t *sh, int source) {
    return source != SRC_LIVEVIEW && atomic_load(&sh->enc_failed) ? SRC_LIVEVIEW : source;
}

void status_enc_slow(status_shared_t *sh) {
    int expect = ENC_FAIL_NONE;
    atomic_compare_exchange_strong(&sh->enc_failed, &expect, ENC_FAIL_SLOW);
}

int enc_judge(int kbps, int fps, size_t first_au, unsigned aus, unsigned offered, uint64_t elapsed_us) {
    if (kbps <= 0 || fps <= 0) return ENC_JUDGE_OK;
    uint64_t budget = (uint64_t)kbps * 125u / (unsigned)fps;      /* bytes a frame */
    if (first_au > ENC_JUDGE_IDR_BUDGETS * budget) return ENC_JUDGE_BIG_IDR;
    if (elapsed_us < ENC_JUDGE_WINDOW_US) return ENC_JUDGE_WAIT;
    return (uint64_t)aus * 2u < offered ? ENC_JUDGE_SLOW : ENC_JUDGE_OK;
}

int source_paused(uint64_t last_frame_us, uint64_t now_us) {
    return last_frame_us && now_us > last_frame_us && now_us - last_frame_us > SOURCE_PAUSE_US;
}

int bridge_reexec_due(int enc_failed, int kids, int reexecs, int max) {
    return enc_failed != ENC_FAIL_NONE && kids == 0 && reexecs < max;
}

void bridge_exec_self(char *const argv[]) {
    char self[256];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) return;
    self[n] = 0;
    execv(self, argv);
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
    int source = streaming ? atomic_load(&sh->source) : status_source_for(sh, v->idle_source);
    char w[16], h[16], fps[16], kbit[16], target[16], sfps[16];
    number(w, sizeof w, streaming ? atomic_load(&sh->width) : 0);
    number(h, sizeof h, streaming ? atomic_load(&sh->height) : 0);
    number(fps, sizeof fps, streaming ? atomic_load(&sh->fps) : 0);
    number(sfps, sizeof sfps, streaming && source != SRC_LIVEVIEW ? atomic_load(&sh->source_fps) : 0);
    number(kbit, sizeof kbit, streaming ? (long)atomic_load(&sh->kbit_s) : 0);
    number(target, sizeof target, source == SRC_LIVEVIEW ? 0 : streaming ? (long)atomic_load(&sh->target_kbit_s) : v->idle_target_kbit_s);
    const char *wifi = NO_WIFI;
    char copy[STATUS_WIFI_MAX];
    if (atomic_load(&sh->wifi_us) && v->now_us - atomic_load(&sh->wifi_us) < STATUS_WIFI_FRESH_US) {
        snprintf(copy, sizeof copy, "%s", sh->wifi[atomic_load(&sh->wifi_idx)]);
        if (copy[0] == '{') wifi = copy;
    }
    size_t at = 0;
    int bad = put(out, cap, &at,
        "{\"schema\":%d,\"version\":\"%s\",\"uptime_s\":%u,\"source\":\"%s\",\"sources\":[\"%s\",\"%s\"],"
        "\"codec\":\"%s\",\"width\":%s,\"height\":%s,\"fps\":%s,\"kbit_s\":%s,\"target_kbit_s\":%s,"
        "\"drops\":%u,\"stale_drops\":%u,\"write_ms_max\":%u,\"clients\":%d,\"busy\":%s,\"wifi\":%s,\"https\":%d,"
        "\"source_fps\":%s,\"enc_fps\":%d,\"enc_mbit\":%d,\"control\":%s,\"fallback\":%s}",
        STATUS_SCHEMA, v->version, v->uptime_s, status_source_id(source), SOURCES[0], SOURCES[1],
        source == SRC_LIVEVIEW ? "h264" : "hevc", w, h, fps, kbit, target, streaming ? atomic_load(&sh->drops) : 0u,
        streaming ? atomic_load(&sh->stale_drops) : 0u, streaming ? atomic_load(&sh->write_ms_max) : 0u,
        v->clients, v->busy ? "true" : "false", wifi, v->https_port, sfps, v->enc_fps, v->enc_mbit,
        v->control ? "true" : "false", FALLBACK[atomic_load(&sh->enc_failed)]);
    return bad ? 0 : at;
}

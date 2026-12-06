// SPDX-License-Identifier: AGPL-3.0-or-later
#include "control.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "http.h"
#include "tg_contract.h"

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
    c->want = (enc_want_t){ -1, -1 };
    int r;
    if ((r = number(req, n, "fps", TG_HEVC_ENC_FPS_MIN, TG_HEVC_ENC_FPS_MAX, &c->want.fps)) < 0) {
        snprintf(why, wn, "fps must be %d to %d", TG_HEVC_ENC_FPS_MIN, TG_HEVC_ENC_FPS_MAX);
        return -1;
    }
    if ((r = number(req, n, "mbit", TG_HEVC_ENC_MBIT_MIN, TG_HEVC_ENC_MBIT_MAX, &c->want.mbit)) < 0) {
        snprintf(why, wn, "mbit must be %d to %d", TG_HEVC_ENC_MBIT_MIN, TG_HEVC_ENC_MBIT_MAX);
        return -1;
    }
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
    if (!c->stop && c->want.fps < 0 && c->want.mbit < 0) {
        snprintf(why, wn, "nothing to change: fps, mbit or stop");
        return -1;
    }
    return 0;
}

enc_want_t control_effective(const enc_want_t *cfg, const enc_want_t *ov) {
    return (enc_want_t){
        ov->fps >= 0 ? ov->fps : cfg->fps,
        ov->mbit >= 0 ? ov->mbit : cfg->mbit,
    };
}

int pace_set(pace_t *p, int fps, int src_fps) {
    if (src_fps < 1) src_fps = 1;
    if (fps < 1 || fps > src_fps) fps = src_fps;
    p->next_us = 0;
    /* the source's own rate: every frame, however unevenly MDC delivers them */
    p->period_us = fps == src_fps ? 0 : 1000000u / (unsigned)fps;
    p->slack_us = 500000u / (unsigned)src_fps;
    return fps;
}

int pace_admit(pace_t *p, uint64_t t_us) {
    if (!p->period_us) return 1;
    if (p->next_us && t_us + p->slack_us < p->next_us) return 0;
    /* keep the phase (50 -> 30 takes 3 of every 5), but never catch up on a gap in the source */
    p->next_us = p->next_us && t_us < p->next_us + p->period_us ? p->next_us + p->period_us : t_us + p->period_us;
    return 1;
}

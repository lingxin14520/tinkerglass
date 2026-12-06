// SPDX-License-Identifier: AGPL-3.0-or-later
/*
 * hevc_enc.c: the HEVC source we encode ourselves, on the goggles' hardware encoder.
 *
 * A receiver of the media data channel that carries the composited picture (zv900_liveview_lcdc_chn,
 * contract "liveview_lcdc": what DJI's own encoder reads) gets raw NV12 frames as duss_frame_buffers. Such a frame
 * is what the DUSS venc HAL (libduml_hal.so, libduml_vcodec.so, contract "hevc_enc", the layer DJI's own
 * encoders use) takes as input, so the MDC callback hands it to the encoder as it is: nothing is copied
 * (the frames are in memory the CPU reads at about 75 MB/s; copying one took 40 ms). The library
 * takes the frame back when the callback returns, so the callback must not wait for the encoder (it reads
 * a frame for about 20 ms; a callback that waited made MDC queue frames and added 150 ms): at most three frames are
 * in the encoder, and the 4-buffer ring DJI's capture writes into reuses a buffer only after the others.
 * The HAL's stream callback hands the access unit to the sender.
 *
 * Every session starts the encoder afresh, so the first access unit is an IDR frame. A new key
 * frame later (a viewer fell behind) is made the same way: drain, stop, set_cfg, start; that costs
 * a few milliseconds. A change of frame rate, size or bitrate (POST /control) restarts it the same way.
 *
 * Frame rate: the source's own (lcdc 50 fps) or fewer: the callback skips frames evenly (control.h, pace_t), and the
 * rate control is told the kept rate. The size is the source's: a smaller encoded size (cfg 0x04/0x08) crops it. The HAL writes the VPS/SPS/PPS once, as extradata; they are put in front of every IDR
 * frame here. NAL units of the types the HAL adds that are not HEVC's (41 and up) are dropped.
 *
 * The struct layouts and call shapes are our own description of the HAL, learned by calling DJI's libraries on the
 * goggles at run time and watching what they read and write; nothing of theirs is in this repository.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "bridge.h"
#include "control.h"
#include "mdc.h"
#include "status.h"
#include "tg_contract.h"

#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define PTR(p, o) (*(void **)((uint8_t *)(p) + (o)))

/* duss_frame_buffer fields of the MDC frames (as drone.c) */
#define FB_MEM_HANDLE 0x20
#define FB_FORMAT 0x28
#define FB_W 0x38
#define FB_H 0x3c
#define FB_STRIDE 0x40
#define FB_UV_STRIDE 0x5c
#define FB_UV_OFF 0x60
#define FMT_NV12 2
#define DIM_MAX 4096

/* the encoder's own descriptors. The encode request is read past the two pointers we set (measured: zeros up to 0x1a0
 * keep it healthy whatever follows, nonzero bytes from 0x180 on break it). With a 0x40-byte request the rest was whatever
 * the MDC thread's stack held (canaries, pointers: the same in every frame and session of one bridge process), and that
 * broke the rate control (first IDR at QP 0 or 19, then QP 0 or 51): the bad encoder state (README, "When the encoder
 * fails"). */
enum { STRM_DESC_SZ = 0x1c8, CFG_SZ = 0x120, REQ_SZ = 0x200 };
enum { STRM_MEM = 0x20, STRM_CAP = 0x38, STRM_OFF = 0x3c, STRM_LEN = 0x40, STRM_DATA_OFF = 0x44 };
#define MAX_SB 8
#define ENC_AU_QUEUE 4
/* a viewer that falls behind gets a key frame this often at most: a restart every 0.35 s on a failing link was seen
 * (docs/interference.md); the IDR interval is 1 s anyway */
#define KEY_RESTART_MIN_US 2000000u
#define DRAIN_MS 200
#define ENC_MODE_LIVEVIEW 3
#define EXTRA_MAX 1024
#define STAT_EVERY 250
#define FIRST_AU_MS 1500

typedef struct { const char *name; void *attach, *detach, *reserved; } hal_dev_t;

static struct {
    int (*initialize)(hal_dev_t *);
    int (*device_open)(const char *, void *, void **);
    int (*device_set_cfg)(void *, void *);
    int (*device_start)(void *, void *);
    int (*device_stop)(void *, void *);
    int (*device_close)(void *);
    int (*mem_alloc)(void *, void **, uint32_t, uint32_t, uint32_t, uint32_t);
    int (*mem_free)(void *);
    int (*mem_map)(void *, void **);
    int (*mem_sync_ext)(void *, uint32_t, uint32_t, uint32_t);
    int (*venc_encfrm)(void *, void *);
    int (*venc_get_info)(void *, void *);
    int (*venc_set_ratectrl)(void *, void *);
} hal;

static hal_dev_t g_devs[4];
static int g_hal_up;
static void *g_ion;

typedef struct { void *desc, *va; uint32_t cap; int busy; uint64_t t_cap, t_sub; } sbuf_t;

enum { ST_OFF, ST_WAIT, ST_RUN };

static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cv = PTHREAD_COND_INITIALIZER;
static au_t g_q[ENC_AU_QUEUE];
static int g_head, g_count;
static int g_state, g_dead, g_need_key, g_kbps, g_fps;
static enc_want_t g_want, g_pend;          /* asked; a change waiting for the callback thread (g_reconf) */
static int g_reconf;
static pace_t g_pace;
static unsigned long g_skipped;            /* source frames left out to keep the frame rate */
static int g_in_callback;                  /* on_buffer calls past the state check: enc_close waits for them */
static unsigned long g_callbacks, g_dropped, g_aus;
static unsigned long g_wait_us, g_sub_us, g_enc_us, g_bytes, g_stat_n;
static uint64_t g_last_restart_us;
static uint64_t g_last_frame_us;           /* the last callback with a frame; 0 until the first */
static int g_paused;
/* enc_judge (status.h) over the first seconds after each start with new settings */
static uint64_t g_judge_t0;
static unsigned g_judge_aus, g_judge_offered;
static size_t g_judge_first;
static int g_verdict;
static void *g_svc, *g_rx, *g_venc;
static uint32_t g_in_stride;
static int g_in_w, g_in_h;                 /* the first frame's size: the encoder's */
static int g_w, g_h;
#define MAX_INFLIGHT 3
/* frames the encoder still reads; buf is the MDC buffer, retained until the encoder gives the frame back: MDC takes a
 * buffer back when its callback returns, and DJI frees the whole ring when it stops the source (playback in the Album),
 * which crashed the encoder's thread reading a frame (SIGSEGV in priv_hevc_callback_event_handler) */
static struct { const void *fb; void *buf; uint64_t mem; uint64_t t_sub; } g_in[MAX_INFLIGHT];
static sbuf_t g_sb[MAX_SB];
static int g_nsb;
static uint8_t g_cfg[CFG_SZ];
static uint8_t g_extra[EXTRA_MAX];
static uint32_t g_extra_n;

static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }

static int hal_load(char *why, size_t n) {
    if (g_hal_up) return 0;
    static const char *const libs[] = TG_HEVC_ENC_LIBS;
    void *h[TG_HEVC_ENC_LIBS_COUNT];
    for (int i = 0; i < TG_HEVC_ENC_LIBS_COUNT; i++) {
        char path[200];
        snprintf(path, sizeof path, "%s/%s", TG_PATH_DJI_LIB_DIR, libs[i]);
        h[i] = dlopen(path, RTLD_NOW | RTLD_GLOBAL);
        if (!h[i]) { snprintf(why, n, "hevc: cannot load %s: %s", path, dlerror()); return -1; }
    }
    void *hh = h[0], *vc = h[1];
#define L(lib, f, name) do { *(void **)&hal.f = dlsym(lib, name); \
        if (!hal.f) { snprintf(why, n, "hevc: %s is missing (a different firmware?)", name); return -1; } } while (0)
    L(hh, initialize, "duss_hal_initialize");
    L(hh, device_open, "duss_hal_device_open");
    L(hh, device_set_cfg, "duss_hal_device_set_cfg");
    L(hh, device_start, "duss_hal_device_start");
    L(hh, device_stop, "duss_hal_device_stop");
    L(hh, device_close, "duss_hal_device_close");
    L(hh, mem_alloc, "duss_hal_mem_alloc");
    L(hh, mem_free, "duss_hal_mem_free");
    L(hh, mem_map, "duss_hal_mem_map");
    L(hh, mem_sync_ext, "duss_hal_mem_sync_ext");
    L(vc, venc_encfrm, "duss_hal_venc_encfrm");
    L(vc, venc_get_info, "duss_hal_venc_get_info");
    L(vc, venc_set_ratectrl, "duss_hal_venc_set_ratectrl");
#undef L
    void *av = dlsym(vc, "duss_hal_attach_dji_venc"), *dv = dlsym(vc, "duss_hal_detach_dji_venc");
    void *ai = dlsym(hh, "duss_hal_attach_ion_mem"), *di = dlsym(hh, "duss_hal_detach_ion_mem");
    if (!av || !dv || !ai || !di) { snprintf(why, n, "hevc: the encoder's attach functions are missing"); return -1; }
    g_devs[0] = (hal_dev_t){ TG_HEVC_ENC_VENC_DEVICE, av, dv, NULL };
    g_devs[1] = (hal_dev_t){ TG_HEVC_ENC_ION_DEVICE, ai, di, NULL };
    int r = hal.initialize(g_devs);
    uint32_t zero = 0;
    if (r == 0) r = hal.device_open(TG_HEVC_ENC_ION_DEVICE, &zero, &g_ion);
    if (r == 0) r = hal.device_start(g_ion, &zero);
    if (r != 0) { snprintf(why, n, "hevc: the encoder's memory service did not start (%d)", r); return -1; }
    g_hal_up = 1;
    return 0;
}

static void flush_locked(void) {
    for (; g_count; g_count--, g_head = (g_head + 1) % ENC_AU_QUEUE) free(g_q[g_head].data);
}

/* The HAL's access unit with its non-HEVC NAL units dropped and the parameter sets in front of an IDR frame that has
 * none; malloc'd. */
static uint8_t *finish_au(const uint8_t *in, size_t n, size_t *out_n, int *key) {
    size_t starts[64], nal_n = 0;
    for (size_t i = 0; i + 3 <= n && nal_n < 64; i++) {
        if (in[i] == 0 && in[i + 1] == 0 && in[i + 2] == 1) {
            starts[nal_n++] = (i > 0 && in[i - 1] == 0) ? i - 1 : i;
            i += 2;
        }
    }
    uint8_t *out = malloc(n + g_extra_n);
    if (!out) return NULL;
    size_t o = g_extra_n;
    int idr = 0, ps = 0;
    for (size_t k = 0; k < nal_n; k++) {
        size_t s = starts[k], e = k + 1 < nal_n ? starts[k + 1] : n;
        size_t hdr = in[s] == 0 && in[s + 1] == 0 && in[s + 2] == 0 ? 4 : 3;
        if (s + hdr >= e) continue;
        int type = (in[s + hdr] >> 1) & 0x3f;
        if (type >= 41) continue;
        if (type >= 16 && type <= 21) idr = 1;
        if (type == 32) ps = 1;
        memcpy(out + o, in + s, e - s);
        o += e - s;
    }
    size_t start = 0;
    if (idr && !ps && g_extra_n) memcpy(out, g_extra, g_extra_n);
    else start = g_extra_n;
    *out_n = o - start;
    *key = idr;
    if (start) memmove(out, out + start, *out_n);
    return out;
}

static int on_stream_full(void *user, void *out) {
    (void)user;
    uint64_t t = now_us();
    void *sb = *(void **)out;
    int i = -1;
    for (int k = 0; k < g_nsb; k++) if (g_sb[k].desc == sb) { i = k; break; }
    if (i < 0) return 0;
    uint32_t len = U32(sb, STRM_LEN), off = U32(sb, STRM_OFF), doff = U32(sb, STRM_DATA_OFF);
    uint64_t o = (uint64_t)off + doff;
    uint8_t *data = NULL;
    size_t n = 0;
    int key = 0;
    if (len && o + len <= g_sb[i].cap) {
        hal.mem_sync_ext(PTR(sb, STRM_MEM), 1u, (uint32_t)o & ~63u, (uint32_t)((len + 127u) & ~63u));
        data = finish_au((uint8_t *)g_sb[i].va + o, len, &n, &key);
    }
    pthread_mutex_lock(&g_mu);
    uint64_t cap = g_sb[i].t_cap;
    g_enc_us += t - g_sb[i].t_sub;
    g_sb[i].busy = 0;
    if (data && g_state == ST_RUN) {
        if (g_count == ENC_AU_QUEUE) {
            free(g_q[g_head].data);
            g_head = (g_head + 1) % ENC_AU_QUEUE;
            g_count--;
            g_dropped++;
            g_need_key = 1;
        }
        g_q[(g_head + g_count++) % ENC_AU_QUEUE] = (au_t){ data, n, cap, t, key };
        g_aus++;
        if (g_verdict == ENC_JUDGE_WAIT) {
            g_judge_aus++;
            if (key && !g_judge_first) g_judge_first = n;
        }
        g_bytes += n;
        data = NULL;
    }
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mu);
    free(data);
    return 0;
}

static int on_frame_empty(void *user, void *out) {
    (void)user;
    void *p = *(void **)out, *buf = NULL;
    pthread_mutex_lock(&g_mu);
    for (int k = 0; k < MAX_INFLIGHT; k++) {
        if (g_in[k].fb && (p == g_in[k].fb || (uint64_t)(uintptr_t)p == g_in[k].mem)) {
            g_wait_us += now_us() - g_in[k].t_sub;
            g_in[k].fb = NULL;
            buf = g_in[k].buf;
            g_in[k].buf = NULL;
            break;
        }
    }
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mu);
    if (buf) mdc.buffer_release(buf);
    return 0;
}

static int alloc_buffer(void **desc, void **va, uint32_t size, size_t dz) {
    *desc = calloc(1, dz);
    if (!*desc) return -1;
    if (hal.mem_alloc(g_ion, (void **)((uint8_t *)*desc + 0x20), size, 0x200, 0, 0) != 0) return -1;
    return hal.mem_map(PTR(*desc, 0x20), va) != 0 || !*va ? -1 : 0;
}

static void free_buffers(void) {
    for (int i = 0; i < g_nsb; i++) {
        if (g_sb[i].desc && PTR(g_sb[i].desc, STRM_MEM)) hal.mem_free(PTR(g_sb[i].desc, STRM_MEM));
        free(g_sb[i].desc);
    }
    memset(g_sb, 0, sizeof g_sb);
    g_nsb = 0;
}

static void build_cfg(void) {
    memset(g_cfg, 0, sizeof g_cfg);
    U32(g_cfg, 0x00) = 2;
    U32(g_cfg, 0x04) = (uint32_t)g_w;
    U32(g_cfg, 0x08) = (uint32_t)g_h;
    U32(g_cfg, 0x14) = (uint32_t)g_fps;
    U32(g_cfg, 0x18) = 1;
    U32(g_cfg, 0x28) = 1;                  /* HEVC */
    U32(g_cfg, 0x2c) = (uint32_t)g_kbps * 1000u;
    U32(g_cfg, 0x30) = ENC_MODE_LIVEVIEW;
    U32(g_cfg, 0x34) = 1;
    U32(g_cfg, 0x54) = (uint32_t)g_w;
    U32(g_cfg, 0x58) = (uint32_t)g_h;
    U32(g_cfg, 0xb0) = 1;
    U32(g_cfg, 0xc0) = (uint32_t)(g_fps * TG_HEVC_ENC_IDR_INTERVAL_S);
    U32(g_cfg, 0x104) = 4;
    PTR(g_cfg, 0x70) = (void *)on_stream_full;
    PTR(g_cfg, 0x78) = &g_state;
    PTR(g_cfg, 0x88) = (void *)on_frame_empty;
    PTR(g_cfg, 0x90) = &g_state;
}

static int venc_start(void) {
    uint32_t rate[3] = { (uint32_t)g_kbps * 1000u, (uint32_t)g_fps, 1 };
    int r = hal.device_set_cfg(g_venc, g_cfg);
    if (r == 0) r = hal.device_start(g_venc, g_cfg);
    if (r == 0) r = hal.venc_set_ratectrl(g_venc, rate);
    return r;
}

/* The parameter sets of the configured stream (they change with the size). 0, or -1 */
static int fetch_extra(void) {
    uint32_t extra = 0;
    void *info[4] = { 0 };
    U32(info, 0x00) = 2;
    PTR(info, 0x10) = &extra;
    if (hal.venc_get_info(g_venc, info) != 0 || !extra || extra > EXTRA_MAX) return -1;
    U32(info, 0x00) = 1;
    PTR(info, 0x10) = g_extra;
    if (hal.venc_get_info(g_venc, info) != 0) return -1;
    g_extra_n = extra;
    return 0;
}

/* g_w, g_h, g_fps, g_kbps and the pace from g_want and the source's size */
static void plan(void) {
    g_w = g_in_w & ~1;
    g_h = g_in_h & ~1;
    g_fps = pace_set(&g_pace, g_want.fps, TG_HEVC_ENC_SCREEN_FPS);
    g_kbps = g_want.mbit * 1000;
}

static int venc_stop(void) {
    uint32_t stop_cfg[16] = { 0 };
    return hal.device_stop(g_venc, stop_cfg);
}

static struct timespec deadline(int ms) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += ms / 1000;
    ts.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) { ts.tv_nsec -= 1000000000L; ts.tv_sec++; }
    return ts;
}

/* frames the encoder still reads or encodes */
static int busy_count(void) {
    int busy = 0;
    pthread_mutex_lock(&g_mu);
    for (int j = 0; j < g_nsb; j++) busy += g_sb[j].busy;
    for (int j = 0; j < MAX_INFLIGHT; j++) busy += g_in[j].fb != NULL;
    pthread_mutex_unlock(&g_mu);
    return busy;
}

static void drain(void) {
    for (int k = 0; k < DRAIN_MS && busy_count(); k++) usleep(1000);
}

/* The encoder is stopped: give back the frames it still held */
static void in_drop_all(void) {
    void *bufs[MAX_INFLIGHT];
    pthread_mutex_lock(&g_mu);
    for (int k = 0; k < MAX_INFLIGHT; k++) bufs[k] = g_in[k].buf;
    memset(g_in, 0, sizeof g_in);
    pthread_mutex_unlock(&g_mu);
    for (int k = 0; k < MAX_INFLIGHT; k++) if (bufs[k]) mdc.buffer_release(bufs[k]);
}

static void judge_reset_locked(void) {
    g_judge_t0 = now_us();
    g_judge_aus = g_judge_offered = 0;
    g_judge_first = 0;
    g_verdict = ENC_JUDGE_WAIT;
}

/* A new IDR frame, or new settings (reconf): restart the encoder. Only the MDC callback thread calls this, between two
 * submissions. */
static void restart(int reconf) {
    uint64_t t = now_us();
    if (!reconf && t - g_last_restart_us < KEY_RESTART_MIN_US) return;
    drain();
    pthread_mutex_lock(&g_mu);
    g_need_key = 0;
    if (reconf) {
        g_want = g_pend;
        g_reconf = 0;
        judge_reset_locked();
    }
    pthread_mutex_unlock(&g_mu);
    int bad = venc_stop() != 0;
    in_drop_all();
    if (reconf && !bad) {
        pthread_mutex_lock(&g_mu);
        plan();
        pthread_mutex_unlock(&g_mu);
        build_cfg();
    }
    if (bad || venc_start() != 0 || (reconf && fetch_extra() != 0)) {
        vlog("hevc: the encoder did not restart%s", reconf ? " with the new settings" : " for a key frame");
        pthread_mutex_lock(&g_mu);
        g_dead = 1;
        pthread_cond_broadcast(&g_cv);
        pthread_mutex_unlock(&g_mu);
    }
    g_last_restart_us = now_us();
}

static void on_buffer(void *attr, void *buf, int flag, void *ctx) {
    (void)attr; (void)flag; (void)ctx;
    uint64_t t0 = now_us();
    uint8_t *fb = NULL;
    if (mdc.buffer_get_fb(buf, (void **)&fb) != 0 || !fb) return;
    uint32_t fmt = rd32(fb + FB_FORMAT), w = rd32(fb + FB_W), h = rd32(fb + FB_H);
    pthread_mutex_lock(&g_mu);
    g_callbacks++;
    g_last_frame_us = t0;
    if (g_paused) {
        g_paused = 0;
        vlog("hevc: source resumed");
    }
    int state = g_state;
    if (state == ST_WAIT && fmt == FMT_NV12 && w && h && w <= DIM_MAX && h <= DIM_MAX) {
        g_in_w = (int)w;
        g_in_h = (int)h;
        g_in_stride = rd32(fb + FB_STRIDE);
        pthread_cond_broadcast(&g_cv);
    }
    int key = g_need_key, reconf = g_reconf;
    if (state != ST_RUN) { pthread_mutex_unlock(&g_mu); return; }
    if (fmt != FMT_NV12 || (int)w != g_in_w || (int)h != g_in_h) {
        g_dropped++;
        pthread_mutex_unlock(&g_mu);
        return;
    }
    g_in_callback++;
    pthread_mutex_unlock(&g_mu);
    if (reconf) {
        restart(1);
        vlog("hevc: now %d fps, %d kbit/s", g_fps, g_kbps);
    } else if (key) {
        restart(0);
    }
    int si = -1, ii = -1;
    pthread_mutex_lock(&g_mu);
    if (!pace_admit(&g_pace, t0)) {
        g_skipped++;
        goto out;
    }
    g_judge_offered++;
    for (int k = 0; k < g_nsb && si < 0; k++) if (!g_sb[k].busy) si = k;
    for (int k = 0; k < MAX_INFLIGHT && ii < 0; k++) if (!g_in[k].fb) ii = k;
    if (si < 0 || ii < 0 || g_dead || g_state != ST_RUN) {
        g_dropped++;
        goto out;
    }
    uint64_t t1 = now_us();
    g_sb[si].busy = 1;
    g_sb[si].t_cap = t0;
    g_sb[si].t_sub = t1;
    g_in[ii].fb = fb;
    g_in[ii].buf = buf;
    g_in[ii].mem = rd64(fb + FB_MEM_HANDLE);
    g_in[ii].t_sub = t1;
    pthread_mutex_unlock(&g_mu);
    if (mdc.buffer_retain(buf) != 0) {
        pthread_mutex_lock(&g_mu);
        g_in[ii].fb = NULL;
        g_in[ii].buf = NULL;
        g_sb[si].busy = 0;
        g_dropped++;
        goto out;
    }
    uint8_t req[REQ_SZ] = { 0 };
    *(void **)(req + 0x00) = fb;
    *(void **)(req + 0x10) = g_sb[si].desc;
    int r = hal.venc_encfrm(g_venc, req);
    uint64_t t2 = now_us();
    pthread_mutex_lock(&g_mu);
    if (r != 0) {
        void *held = g_in[ii].buf;
        g_in[ii].fb = NULL;
        g_in[ii].buf = NULL;
        g_sb[si].busy = 0;
        g_dropped++;
        pthread_mutex_unlock(&g_mu);
        mdc.buffer_release(held);
        pthread_mutex_lock(&g_mu);
    } else {
        g_sub_us += t2 - t1;
        if (++g_stat_n == STAT_EVERY) {
            vlog("hevc: %d frames, submit %.2f ms, input held %.1f ms, encode %.1f ms, %.1f kB per frame",
                 STAT_EVERY, (double)g_sub_us / STAT_EVERY / 1000.0, (double)g_wait_us / STAT_EVERY / 1000.0,
                 (double)g_enc_us / STAT_EVERY / 1000.0, (double)g_bytes / STAT_EVERY / 1000.0);
            g_stat_n = 0;
            g_wait_us = g_sub_us = g_enc_us = g_bytes = 0;
        }
    }
out:
    g_in_callback--;
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mu);
}

static void on_channel_changed(void *attr, void *chan, void *ctx) {
    (void)attr; (void)chan; (void)ctx;
    vlog("hevc: the channel changed");
}

static void on_status(int status, void *user) {
    (void)user;
    if (status != 1) return;
    pthread_mutex_lock(&g_mu);
    g_dead = 1;
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mu);
}

static int attach(const char *name, int id, char *why, size_t n) {
    chan_attr_t ca;
    memset(&ca, 0, sizeof ca);
    ca.type = 0;
    ca.name = name;
    ca.device = TG_LIVEVIEW_LCDC_DEVICE;
    ca.channel_id = id;
    ca.pri = TG_LIVEVIEW_LCDC_PRI;
    ca.periodic = TG_LIVEVIEW_LCDC_PERIODIC;
    ca.buffer_type = TG_LIVEVIEW_LCDC_BUFFER_TYPE;
    ca.buffer_size = TG_LIVEVIEW_LCDC_BUFFER_SIZE;
    ca.buffer_size2 = TG_LIVEVIEW_LCDC_BUFFER_SIZE2;
    ca.max_buffer_count = TG_LIVEVIEW_LCDC_MAX_BUFFER_COUNT;
    ca.async_receive = TG_LIVEVIEW_LCDC_ASYNC_RECEIVE;
    void *chan = NULL;
    if (mdc.get_channel(g_svc, &ca, &chan) != 0 || !chan) {
        snprintf(why, n, "hevc: channel %s is not available (no liveview running?)", name);
        return -1;
    }
    recv_attr_t ra;
    memset(&ra, 0, sizeof ra);
    ra.name = TG_LIVEVIEW_LCDC_RECEIVER_NAME;
    ra.channel = chan;
    ra.on_buffer = on_buffer;
    ra.on_channel_changed = on_channel_changed;
    if (mdc.create_receiver(g_svc, &ra, &g_rx) != 0 || !g_rx) {
        snprintf(why, n, "hevc: cannot subscribe to channel %s", name);
        return -1;
    }
    return 0;
}

static void detach(void) {
    if (g_rx) mdc.receiver_release(g_rx);
    g_rx = NULL;
}

static int wait_au_locked(int ms) {
    struct timespec ts = deadline(ms);
    while (!g_count && !g_dead) if (pthread_cond_timedwait(&g_cv, &g_mu, &ts) == ETIMEDOUT) break;
    return g_count;
}

static int wait_first(int ms) {
    struct timespec ts = deadline(ms);
    pthread_mutex_lock(&g_mu);
    while (!g_in_w && !g_dead) if (pthread_cond_timedwait(&g_cv, &g_mu, &ts) == ETIMEDOUT) break;
    int r = g_in_w;
    pthread_mutex_unlock(&g_mu);
    return r;
}

static int venc_open(char *why, size_t n) {
    plan();
    build_cfg();
    int r = hal.device_open(TG_HEVC_ENC_VENC_DEVICE, NULL, &g_venc);
    if (r != 0) { snprintf(why, n, "hevc: cannot open the encoder (%d)", r); g_venc = NULL; return -1; }
    r = hal.device_set_cfg(g_venc, g_cfg);
    if (r == 0) r = hal.device_start(g_venc, g_cfg);
    if (r != 0) { snprintf(why, n, "hevc: the encoder did not start (%d)", r); return -1; }
    g_extra_n = 0;
    if (fetch_extra() != 0) { snprintf(why, n, "hevc: the encoder gave no parameter sets"); return -1; }
    g_nsb = TG_HEVC_ENC_STREAM_BUFFERS;
    for (int i = 0; i < g_nsb; i++) {
        if (alloc_buffer(&g_sb[i].desc, &g_sb[i].va, TG_HEVC_ENC_STREAM_BUFFER_BYTES, STRM_DESC_SZ) < 0) { snprintf(why, n, "hevc: out of encoder memory"); return -1; }
        U32(g_sb[i].desc, STRM_CAP) = TG_HEVC_ENC_STREAM_BUFFER_BYTES;
        U32(g_sb[i].desc, STRM_OFF) = 0;
        g_sb[i].cap = TG_HEVC_ENC_STREAM_BUFFER_BYTES;
    }
    uint32_t rate[3] = { (uint32_t)g_kbps * 1000u, (uint32_t)g_fps, 1 };
    if (hal.venc_set_ratectrl(g_venc, rate) != 0) { snprintf(why, n, "hevc: the encoder refused the bit rate"); return -1; }
    return 0;
}

int enc_open(const enc_want_t *want, char *why, size_t n) {
    char r[160];
    if (hal_load(why, n) != 0) return ENC_UNAVAILABLE;
    if (mdc_load(r, sizeof r) < 0) { snprintf(why, n, "hevc: %s", r); return -1; }
    pthread_mutex_lock(&g_mu);
    flush_locked();
    g_head = g_count = 0;
    g_dead = 0;
    g_need_key = 0;
    g_callbacks = g_dropped = g_aus = g_skipped = 0;
    g_want = *want;
    g_reconf = 0;
    g_wait_us = g_sub_us = g_enc_us = g_bytes = g_stat_n = 0;
    g_in_w = g_in_h = 0;
    g_last_restart_us = 0;
    g_last_frame_us = 0;
    g_paused = 0;
    g_state = ST_WAIT;
    pthread_mutex_unlock(&g_mu);
    if (mdc.connect(0, on_status, NULL, &g_svc) != 0 || !g_svc) {
        snprintf(why, n, "hevc: the media data service is not reachable");
        enc_close();
        return -1;
    }
    char last[200] = "";
    int got = attach(TG_LIVEVIEW_LCDC_CHANNEL, TG_LIVEVIEW_LCDC_CHANNEL_ID, last, sizeof last) == 0;
    if (got && !wait_first(TG_LIVEVIEW_LCDC_FIRST_FRAME_MS)) {
        snprintf(last, sizeof last, "hevc: no video within %d s", TG_LIVEVIEW_LCDC_FIRST_FRAME_MS / 1000);
        detach();
        got = 0;
    }
    if (!got) { snprintf(why, n, "%s", last); enc_close(); return -1; }
    if (venc_open(why, n) < 0) { enc_close(); return ENC_UNAVAILABLE; }
    pthread_mutex_lock(&g_mu);
    g_state = ST_RUN;
    judge_reset_locked();
    int got_au = wait_au_locked(FIRST_AU_MS);
    pthread_mutex_unlock(&g_mu);
    if (!got_au) {
        snprintf(why, n, "hevc: the encoder gave no access unit in %d ms", FIRST_AU_MS);
        enc_close();
        return ENC_UNAVAILABLE;
    }
    vlog("hevc: %dx%d (stride %u) at %d fps, %d kbit/s, key frame every %d s", g_w, g_h, g_in_stride, g_fps, g_kbps,
         TG_HEVC_ENC_IDR_INTERVAL_S);
    return 0;
}

void enc_size(int *w, int *h) {
    pthread_mutex_lock(&g_mu);
    *w = g_w;
    *h = g_h;
    pthread_mutex_unlock(&g_mu);
}

int enc_fps(void) { return g_fps; }

int enc_kbps(void) { return g_kbps; }

void enc_reconfigure(const enc_want_t *want) {
    pthread_mutex_lock(&g_mu);
    g_pend = *want;
    g_reconf = 1;
    pthread_mutex_unlock(&g_mu);
}

int enc_next(au_t *out, int ms) {
    pthread_mutex_lock(&g_mu);
    if (g_verdict == ENC_JUDGE_WAIT && g_state == ST_RUN) {
        g_verdict = enc_judge(g_kbps, g_fps, g_judge_first, g_judge_aus, g_judge_offered, now_us() - g_judge_t0);
        if (g_verdict > ENC_JUDGE_OK) {
            vlog("hevc: bad encoder state (key frame %zu B, %u of %u frames out): stopping", g_judge_first, g_judge_aus,
                 g_judge_offered);
            g_dead = 1;
        }
    }
    int r;
    if (g_state == ST_RUN && !g_paused && source_paused(g_last_frame_us, now_us())) {
        g_paused = 1;
        vlog("hevc: source paused (no frame for %d s; DJI stops it while a recording plays), waiting", (int)(SOURCE_PAUSE_US / 1000000));
    }
    if (wait_au_locked(ms)) {
        *out = g_q[g_head];
        g_head = (g_head + 1) % ENC_AU_QUEUE;
        g_count--;
        r = 1;
    } else {
        r = g_dead ? -1 : 0;
    }
    pthread_mutex_unlock(&g_mu);
    return r;
}

int enc_verdict(void) { return g_verdict; }

void enc_counters(lv_counters_t *c) {
    pthread_mutex_lock(&g_mu);
    c->callbacks = g_callbacks;
    c->dropped = g_dropped;
    c->queue = (unsigned)g_count;
    pthread_mutex_unlock(&g_mu);
}

void enc_request_key(void) {
    pthread_mutex_lock(&g_mu);
    g_need_key = 1;
    pthread_mutex_unlock(&g_mu);
}

void enc_close(void) {
    if (g_state != ST_OFF) vlog("hevc: %lu frames from the source, %lu left out for the frame rate, %lu access units, %lu dropped", g_callbacks, g_skipped, g_aus, g_dropped);
    pthread_mutex_lock(&g_mu);
    g_state = ST_OFF;
    pthread_cond_broadcast(&g_cv);
    /* MDC may still be inside on_buffer, about to submit to or restart the encoder stopped below */
    while (g_in_callback) pthread_cond_wait(&g_cv, &g_mu);
    pthread_mutex_unlock(&g_mu);
    /* The HAL's own thread encodes after venc_encfrm returns and reads MDC's frame: stop it before MDC takes the
     * frames back (releasing the receiver first crashed that thread when a session ended right after its first frame) */
    if (g_venc) {
        drain();
        venc_stop();
    }
    detach();
    if (g_svc) mdc.disconnect(g_svc);
    g_svc = NULL;
    if (g_venc) {
        hal.device_close(g_venc);
        g_venc = NULL;
    }
    in_drop_all();
    free_buffers();
    pthread_mutex_lock(&g_mu);
    flush_locked();
    pthread_mutex_unlock(&g_mu);
}

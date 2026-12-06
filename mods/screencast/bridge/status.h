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

enum { SRC_LIVEVIEW, SRC_HEVC, SRC_COUNT };

typedef struct {
    atomic_int streaming_pid;
    atomic_int source;          /* SRC_*: every source but the liveview is our HEVC encoder */
    atomic_int width, height, fps;
    atomic_uint kbit_s;
    atomic_uint target_kbit_s;
    atomic_uint drops;
    atomic_uint stale_drops;
    atomic_uint write_ms_max;
    atomic_ullong activity_us;
    atomic_ullong status_us;
    atomic_ullong wifi_us;
    atomic_int wifi_idx;
    atomic_int source_fps;      /* frames a second the source delivered over the last second */
    /* POST /control (control.h): the overrides (-1: the setting), counted by ctl_gen so a stream sees a change */
    atomic_int ctl_gen;
    atomic_int ctl_fps, ctl_mbit;
    atomic_int stop_link;       /* the bridge was stopped with network=down */
    /* The DUSS HEVC library calls exit() on its encoder thread when its rate control produces parameters it rejects,
     * and in the same state may instead crawl at 1 to 2 fps with frames of 400 kB (README, "When the encoder fails").
     * A death shows as enc_pid still naming the reaped session process; a crawl is judged by enc_judge in the session.
     * Either way the bridge serves DJI's liveview from then on (until it re-executes itself, bridge_reexec_due). */
    atomic_int enc_pid;         /* the session process whose HEVC encoder is open, or 0 */
    atomic_int enc_failed;      /* ENC_FAIL_*: why our encoder is off */
    char peer[16];
    char wifi[2][STATUS_WIFI_MAX];
} status_shared_t;

typedef struct {
    const char *version;
    unsigned uptime_s;
    int busy;
    int clients;
    int https_port;
    int idle_source;
    int idle_target_kbit_s;
    int enc_fps, enc_mbit;  /* our encoder's settings in effect (control_effective) */
    int control;                        /* POST /control is served (on the viewer ports) */
    uint64_t now_us;
} status_view_t;

enum { ENC_FAIL_NONE, ENC_FAIL_DIED, ENC_FAIL_SLOW };

const char *status_source_id(int source);
int status_source_index(const char *id);

/* The HEVC encoder of session process pid is open, or was closed in order */
void status_enc_opened(status_shared_t *sh, int pid);
void status_enc_closed(status_shared_t *sh, int pid);
/* The bridge reaped session process pid: 1 when it died with its encoder open (enc_failed becomes ENC_FAIL_DIED) */
int status_enc_reaped(status_shared_t *sh, int pid);
/* A session judged its encoder bad (enc_judge): enc_failed becomes ENC_FAIL_SLOW unless it is set already */
void status_enc_slow(status_shared_t *sh);
/* The source to serve when source is asked: the liveview instead of our encoder once it failed */
int status_source_for(status_shared_t *sh, int source);

/* Our encoder's first seconds after it (re)started. ENC_JUDGE_WAIT: not known yet; ENC_JUDGE_BIG_IDR: the first key
 * frame is over ENC_JUDGE_IDR_BUDGETS frames' worth of the bitrate (the bad state's QP 0 IDR: 430 kB at 4 Mbit/s and
 * 50 fps, against 14 to 25 kB when healthy; the QP itself is not parsed, hence the margin); ENC_JUDGE_SLOW: over the
 * first ENC_JUDGE_WINDOW_US fewer access units came out than half the frames handed in at the asked rate (the bad
 * state: 34 of 128; counting what the source offered, not fps, keeps a source that slows down, a screen that sleeps,
 * from reading as a bad encoder). first_au: bytes of the first key frame (0: none yet). */
enum { ENC_JUDGE_WAIT, ENC_JUDGE_OK, ENC_JUDGE_BIG_IDR, ENC_JUDGE_SLOW };
#define ENC_JUDGE_IDR_BUDGETS 10
#define ENC_JUDGE_WINDOW_US 2000000ull
int enc_judge(int kbps, int fps, size_t first_au, unsigned aus, unsigned offered, uint64_t elapsed_us);

/* The source (DJI's lcdc channel) gives no frames while the Album plays a recording: it is paused once nothing came for
 * SOURCE_PAUSE_US since the last frame (0: no frame yet, not paused) */
#define SOURCE_PAUSE_US 1000000ull
int source_paused(uint64_t last_frame_us, uint64_t now_us);

/* Should our encoder fail in a way that lasts as long as the bridge process (forked sessions inherit its memory; the
 * known cause, a short encode request, is fixed in hevc_enc.c), a new process draws again. 1 when the bridge should
 * re-execute itself now: our encoder failed, no session process runs, and fewer than max re-executions so far. */
#define BRIDGE_REEXEC_MAX 2
int bridge_reexec_due(int enc_failed, int kids, int reexecs, int max);

/* Executes this program again in place (same pid) by the path of its binary, not /proc/self/exe: the kernel names the
 * process (/proc/<pid>/comm) after the path it executes, and a newer bridge or the menu's toggle finds a running bridge
 * by that name, so a bridge named "exe" could no longer be stopped and kept its ports. Returns only on failure. */
void bridge_exec_self(char *const argv[]);

void status_wifi_store(status_shared_t *sh, const char *json, uint64_t now_us);
size_t status_json(char *out, size_t cap, status_shared_t *sh, const status_view_t *v);

#endif

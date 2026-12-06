// SPDX-License-Identifier: AGPL-3.0-or-later
/*
 * screencast_bridge — streams the drone's video (the liveview, or the camera picture) to a PC
 * over tinkerglass' USB video interface (the one PC Display uses the other way; one of them at
 * a time).
 *
 * Wire format: records of a 4-byte big-endian length and a payload that starts with a 4-byte
 * ASCII tag; integers big-endian. A record is at most TG_LIMIT_SCREENCAST_RECORD_MAX bytes
 * (contract/device.json, the PC's reader checks the same limit).
 *
 *   PC -> goggles
 *     HELO  u32 version, u32 nonce, u32 pixfmt, u32 scale, u32 fps
 *           (0 for scale or fps: the bridge's default. pixfmt 0 or H264: DJI's H.264 liveview. pixfmt HEVC:
 *           the client decodes either codec, so it gets the video source the mod setting source chooses, HEVC
 *           from our encoder, or the liveview when that is the setting or the encoder cannot start; INFO names
 *           which. Clients from before HEVC send 0 or H264 and never get HEVC. With these scale and fps must
 *           be 0; with pixfmt NV12, the drone's camera picture, scale and fps thin it)
 *     PING  u64 pc_us
 *     QUIT
 *   goggles -> PC
 *     INFO  u32 version, u32 nonce, u32 w, u32 h, u32 fps, u32 pixfmt (the codec or format that
 *           FRAM carries: a PC that asked for 0 learns here whether it is H264 or HEVC)
 *     FRAM  u64 pts_us, u32 seq, frame (with pixfmt H264 or HEVC one Annex-B
 *           access unit: an IDR frame comes with its SPS/PPS (HEVC: VPS/SPS/PPS) in front,
 *           and the first frame of a session is one; seq counts the frames sent, so a gap
 *           never appears; the stream resumes at an IDR frame after a drop; with pixfmt NV12 one
 *           frame of the drone's camera, w x h from INFO: w*h bytes of Y, then w*h/2 bytes of
 *           interleaved U and V, no padding; INFO comes after the first frame is in, so w x h
 *           are the real size; the newest frame wins when the PC is behind)
 *     STMP  u32 seq, u64 tap_us, u64 done_us, u64 send_us: in front of each FRAM, the bridge's CLOCK_MONOTONIC
 *           (now_us) when the picture reached the bridge from its source (the MDC callback; for DJI's liveview
 *           when its access unit did), when the encoder finished the access unit, and when the write of the
 *           FRAM began; the PC's latency measurement (PONG gives the clock offset). Readers ignore unknown tags
 *     PONG  u64 pc_us, u64 device_us
 *     STAT  u64 device_us, u32 interval_ms, then over that interval: u32 in (frames the source
 *           made: MDC callbacks), u32 sent (FRAM records), u32 dropped
 *           (frames the bridge threw away or skipped), u32 queue (frames waiting now), u32 bytes
 *           (frame bytes sent), u32 min_frame, u32 max_frame, u32 keys (IDR frames sent),
 *           u32 lag_us (mean time from a frame's pts to the end of its write, USB or TCP), u32
 *           write_max_us (longest write); once a second
 *     DONE  reason (text)
 *
 * The interface's endpoints may still hold bytes of an earlier session in either direction.
 * The bridge skips everything before a HELO record; the PC skips everything before the INFO
 * that carries its HELO's nonce. Both records have a fixed size, so their first 8 bytes are a
 * constant to look for.
 */
#ifndef TG_SCREENCAST_BRIDGE_H
#define TG_SCREENCAST_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#include "control.h"
#include "tg_contract.h"
#include "tg_usbvideo.h"

#define SCREENCAST_VERSION      5u
#define SCREENCAST_PIXFMT_H264  1u
#define SCREENCAST_PIXFMT_NV12  2u
#define SCREENCAST_PIXFMT_HEVC  3u
#define SCREENCAST_HELO_BODY    20u
#define SCREENCAST_INFO_BODY    24u
#define SCREENCAST_STAT_BODY    52u
#define SCREENCAST_STMP_BODY    28u
#define SCREENCAST_FRAM_HEAD    20u    /* length, tag, pts, seq */

_Static_assert(SCREENCAST_FRAM_HEAD + TG_LIMIT_LIVEVIEW_AU_MAX + TG_LIMIT_LIVEVIEW_EXTRA_MAX <= TG_LIMIT_SCREENCAST_RECORD_MAX,
               "a liveview access unit fits a record");
_Static_assert(SCREENCAST_FRAM_HEAD + TG_LIVEVIEW_CLEAN_FRAME_MAX <= TG_LIMIT_SCREENCAST_RECORD_MAX,
               "a drone frame fits a record");

uint64_t now_us(void);
/* $TG_RUN_DIR/<name>, default tinkerglass's run/screencast */
const char *tmp_path(const char *name);

/* ---- liveview.c: the encoded liveview stream of dji_media_server (contract "liveview") --- */
typedef struct {
    uint8_t *data;              /* malloc'd; the receiver frees it */
    size_t n;
    uint64_t pts_us;            /* now_us() when it arrived */
    uint64_t done_us;           /* now_us() when the encoder finished it (0: pts_us) */
    int key;                    /* starts with the parameter sets (SPS/PPS, HEVC's VPS too): a point to start decoding at */
} au_t;

/* 0, or -1 with the reason in why */
int  liveview_open(char *why, size_t n);
/* 1 an access unit in *out; 0 none within ms; -1 the media data service died */
int  liveview_next(au_t *out, int ms);
typedef struct {
    unsigned long callbacks;    /* buffers MDC delivered since open */
    unsigned long dropped;      /* frames thrown away: the PC fell behind, waiting for an IDR frame, or over the requested rate */
    unsigned queue;             /* access units waiting now */
} lv_counters_t;
void liveview_counters(lv_counters_t *c);
void liveview_close(void);

/* ---- drone.c: the drone's camera picture, NV12 frames (contract "liveview_clean") --------- */
typedef struct {
    uint8_t *data;              /* malloc'd, w*h*3/2 bytes (Y plane, then interleaved UV); the receiver frees it */
    size_t n;
    int w, h;
    uint64_t pts_us;            /* now_us() when it arrived */
} dframe_t;

/* scale 1, 2 or 4; at most fps frames a second. 0 once a first frame is queued, or -1 with the reason in why */
int  drone_open(int scale, int fps, char *why, size_t n);
/* the size of the oldest queued frame: 1, or 0 when none */
int  drone_peek_size(int *w, int *h);
/* 1 a frame in *out; 0 none within ms; -1 the media data service died */
int  drone_next(dframe_t *out, int ms);
void drone_counters(lv_counters_t *c);
void drone_close(void);

/* ---- hevc_enc.c: our HEVC encoder on the hardware (contracts "liveview_lcdc", "hevc_enc") ---------------------- */
#define ENC_UNAVAILABLE (-2)
/* 0, -1 with the reason in why, or ENC_UNAVAILABLE when the hardware encoder cannot be used (the caller may forward
 * DJI's stream instead); the first access unit is an IDR frame with its parameter sets in front */
int  enc_open(const enc_want_t *want, char *why, size_t n);
void enc_size(int *w, int *h);     /* the encoded size and rate, and the bitrate in kbit/s in effect */
int  enc_fps(void);
int  enc_kbps(void);
/* new settings (POST /control): applied before the next frame, with a restart and a key frame */
void enc_reconfigure(const enc_want_t *want);
/* 1 an access unit in *out (pts_us: when its picture arrived); 0 none within ms; -1 the media data service died, or
 * the encoder was judged bad (enc_verdict) */
int  enc_next(au_t *out, int ms);
int  enc_verdict(void);             /* ENC_JUDGE_* (status.h) of the encoder's first seconds */
void enc_counters(lv_counters_t *c);
void enc_request_key(void);         /* the next access unit is an IDR frame (the encoder restarts) */
void enc_close(void);

#endif

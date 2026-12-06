// SPDX-License-Identifier: AGPL-3.0-or-later
/* What a viewer may change on a running bridge (POST /control on the viewer ports, http.h), and the encoder plan it
 * leads to. Pure functions: the bridge applies them (screencast_bridge.c, hevc_enc.c), test/control.test.ts tests them.
 *
 *   POST /control?fps=N&mbit=M            our encoder's frame rate (fps_min..fps_max; at most what the source delivers)
 *                                         and constant bitrate (mbit_min..mbit_max). Each key is optional; what is given
 *                                         replaces the setting until the bridge stops (nothing is saved). A running HEVC
 *                                         stream applies it at its next frame (an encoder restart, a few ms, with a key
 *                                         frame); DJI's H.264 liveview has neither.
 *
 * No picture size: the encoder's own size field (cfg 0x04/0x08 below the input's 0x54/0x58) crops the top left corner
 * of the source instead of scaling it (measured on hardware), and nothing else on the path scales.
 *   POST /control?stop=1[&network=down]   ends every stream and the bridge; with network=down the network mod's link goes
 *                                         down too, whatever leave_up says
 */
#ifndef TG_SCREENCAST_CONTROL_H
#define TG_SCREENCAST_CONTROL_H

#include <stddef.h>
#include <stdint.h>

/* the encoder's settings; in an override a field below 0 keeps the setting */
typedef struct {
    int fps;
    int mbit;
} enc_want_t;

typedef struct {
    enc_want_t want;            /* fields not given: -1 */
    int stop;
    int link_down;
} control_t;

/* The query of a POST /control request: 0, or -1 with the reason in why (nothing is applied then). */
int control_parse(const char *req, size_t n, control_t *c, char *why, size_t wn);

/* The settings in effect: each field of ov that is set (>= 0), else cfg's. */
enc_want_t control_effective(const enc_want_t *cfg, const enc_want_t *ov);

/* Keeps fps of a source's src_fps frames a second, evenly: pace_admit says which. */
typedef struct {
    uint64_t next_us;
    uint64_t period_us;
    uint64_t slack_us;          /* half a source interval: a frame this early still counts */
} pace_t;

/* fps is clamped to src_fps (the encoder never repeats frames); returns the rate it will keep */
int  pace_set(pace_t *p, int fps, int src_fps);
int  pace_admit(pace_t *p, uint64_t t_us);

#endif

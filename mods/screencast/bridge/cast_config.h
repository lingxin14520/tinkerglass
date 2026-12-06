// SPDX-License-Identifier: AGPL-3.0-or-later
/* Screen Cast's settings: $TG_CONFIG_FILE (config/screencast.conf), defaults for missing keys. The link itself
 * (mode, name, password, channel) is the network mod's (net_ask.h). */
#ifndef TG_SCREENCAST_CAST_CONFIG_H
#define TG_SCREENCAST_CAST_CONFIG_H

#include <stddef.h>

typedef enum { LEAVE_AUTO, LEAVE_ON, LEAVE_OFF } leave_t;

typedef struct {
    int port;                   /* TCP, the stream */
    int discovery;              /* answer UDP discovery on discovery_port */
    int discovery_port;
    int http;                   /* serve the page and the stream to browsers on http_port */
    int http_port;
    int https;                  /* the same over TLS on https_port (tls.h) */
    int https_port;
    leave_t leave;              /* what happens to a link this bridge brought up, when it stops */
    int source;                 /* SRC_* (status.h) */
    int enc_mbit;               /* our encoder's bitrate */
    int enc_fps;                /* its frame rate (at most the source's) */
} cast_cfg_t;

/* malformed values keep the default; read again for each session and each pass of the bridge's loop (the settings
 * are live) */
void cast_config(cast_cfg_t *c);

/* the bridge's listeners */
enum { CAST_STREAM, CAST_DISCOVERY, CAST_HTTP, CAST_HTTPS, CAST_LISTENERS };
/* the port listener k should be open on by the settings; 0: closed */
int cast_listen_port(const cast_cfg_t *c, int k);
/* the value of key in key=value lines (the first wins): 1, or 0 when missing */
int conf_value(const char *text, const char *key, char *out, size_t n);

#endif

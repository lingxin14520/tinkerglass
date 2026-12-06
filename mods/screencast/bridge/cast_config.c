// SPDX-License-Identifier: AGPL-3.0-or-later
/* The config file: key=value lines, the first of a key wins. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cast_config.h"
#include "status.h"
#include "tg_contract.h"

#define CONFIG_MAX 8192

int conf_value(const char *text, const char *key, char *out, size_t n) {
    size_t kl = strlen(key);
    for (const char *l = text; *l;) {
        if (!strncmp(l, key, kl) && l[kl] == '=') {
            size_t len = strcspn(l + kl + 1, "\r\n");
            if (len >= n) len = n - 1;
            memcpy(out, l + kl + 1, len);
            out[len] = 0;
            return 1;
        }
        const char *nl = strchr(l, '\n');
        if (!nl) break;
        l = nl + 1;
    }
    return 0;
}

static int port_or(const char *s, int def) {
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    return !*s || *end || errno || v < 1 || v > 65535 ? def : (int)v;
}

static int flag_or(const char *s, int def) {
    if (!strcmp(s, "0") || !strcmp(s, "false") || !strcmp(s, "off")) return 0;
    if (!strcmp(s, "1") || !strcmp(s, "true") || !strcmp(s, "on")) return 1;
    return def;
}

static void read_all(const char *path, char *buf, size_t n) {
    buf[0] = 0;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return;
    ssize_t r = read(fd, buf, n - 1);
    close(fd);
    buf[r > 0 ? r : 0] = 0;
}

void cast_config(cast_cfg_t *c) {
    memset(c, 0, sizeof *c);
    c->port = 47800;
    c->discovery = 1;
    c->discovery_port = 47801;
    c->http = 1;
    c->http_port = 47802;
    c->https = 1;
    c->https_port = 47803;
    c->leave = LEAVE_AUTO;
    c->source = SRC_LIVEVIEW;
    c->enc_mbit = TG_HEVC_ENC_MBIT_DEFAULT;
    c->enc_fps = TG_HEVC_ENC_SCREEN_FPS;
    const char *env = getenv("TG_CONFIG_FILE");
    char path[320], text[CONFIG_MAX], v[64];
    snprintf(path, sizeof path, "%s", env && *env ? env : TG_PATH_CONFIG "/screencast.conf");
    read_all(path, text, sizeof text);
    if (conf_value(text, "port", v, sizeof v)) c->port = port_or(v, c->port);
    if (conf_value(text, "discovery", v, sizeof v)) c->discovery = flag_or(v, c->discovery);
    if (conf_value(text, "discovery_port", v, sizeof v)) c->discovery_port = port_or(v, c->discovery_port);
    if (conf_value(text, "http", v, sizeof v)) c->http = flag_or(v, c->http);
    if (conf_value(text, "http_port", v, sizeof v)) c->http_port = port_or(v, c->http_port);
    if (conf_value(text, "https", v, sizeof v)) c->https = flag_or(v, c->https);
    if (conf_value(text, "https_port", v, sizeof v)) c->https_port = port_or(v, c->https_port);
    if (conf_value(text, "leave_up", v, sizeof v)) c->leave = !strcmp(v, "on") ? LEAVE_ON : !strcmp(v, "off") ? LEAVE_OFF : LEAVE_AUTO;
    if (conf_value(text, "source", v, sizeof v)) c->source = !strcmp(v, "gui") ? SRC_HEVC : SRC_LIVEVIEW;
    if (conf_value(text, "enc_mbit", v, sizeof v)) {
        int m = atoi(v);
        c->enc_mbit = m < TG_HEVC_ENC_MBIT_MIN ? TG_HEVC_ENC_MBIT_MIN : m > TG_HEVC_ENC_MBIT_MAX ? TG_HEVC_ENC_MBIT_MAX : m;
    }
    if (conf_value(text, "enc_fps", v, sizeof v)) {
        int f = atoi(v);
        c->enc_fps = f < TG_HEVC_ENC_FPS_MIN ? TG_HEVC_ENC_FPS_MIN : f > TG_HEVC_ENC_FPS_MAX ? TG_HEVC_ENC_FPS_MAX : f;
    }
}

int cast_listen_port(const cast_cfg_t *c, int k) {
    return k == CAST_STREAM ? c->port
         : k == CAST_DISCOVERY ? c->discovery * c->discovery_port
         : k == CAST_HTTP ? c->http * c->http_port
         : c->https * c->https_port;
}

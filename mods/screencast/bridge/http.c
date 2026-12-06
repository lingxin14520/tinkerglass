// SPDX-License-Identifier: AGPL-3.0-or-later
#include "http.h"

#include <stdio.h>
#include <string.h>

static const char *reason(int code) {
    switch (code) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    default: return "Service Unavailable";
    }
}

static const struct { const char *path; http_route_t route; } PATHS[] = {
    { "/", HTTP_PAGE },
    { "/index.html", HTTP_PAGE },
    { "/stream", HTTP_STREAM },
    { "/ping", HTTP_PING },
    { "/status", HTTP_STATUS },
    { "/tls.json", HTTP_TLS_INFO },
    { "/ca", HTTP_CA_PAGE },
    { "/ca.crt", HTTP_CA_CERT },
    { "/ca.mobileconfig", HTTP_CA_PROFILE },
};

static http_route_t route(const char *req, size_t n) {
    size_t m = n >= 5 && !memcmp(req, "GET /", 5) ? 4 : n >= 6 && !memcmp(req, "POST /", 6) ? 5 : 0;
    if (!m) return (n >= 4 && !memcmp(req, "GET ", 4)) || (n >= 5 && !memcmp(req, "POST ", 5)) ? HTTP_BAD : HTTP_METHOD;
    const char *p = req + m;
    size_t len = 0;
    while (m + len < n && !strchr(" ?\r\n", p[len])) len++;
    if (m + len >= n || (p[len] != ' ' && p[len] != '?')) return HTTP_BAD;
    /* POST only for /control (it changes the bridge), and /control only by POST (a prefetch must not stop it) */
    int control = len == 8 && !memcmp(p, "/control", 8);
    if (control != (m == 5)) return HTTP_METHOD;
    if (control) return HTTP_CONTROL;
    for (size_t i = 0; i < sizeof PATHS / sizeof PATHS[0]; i++)
        if (len == strlen(PATHS[i].path) && !memcmp(p, PATHS[i].path, len)) return PATHS[i].route;
    return HTTP_NOT_FOUND;
}

int http_request(const char *req, size_t n, http_route_t *r) {
    for (size_t i = 0; i + 3 < n; i++) {
        if (!memcmp(req + i, "\r\n\r\n", 4)) {
            *r = route(req, n);
            return 1;
        }
    }
    return n >= HTTP_REQUEST_MAX ? -1 : 0;
}

int http_query(const char *req, size_t n, const char *key, char *out, size_t cap) {
    size_t line = 0;
    while (line < n && req[line] != '\r' && req[line] != '\n') line++;
    const char *q = memchr(req, '?', line);
    if (!q) return 0;
    const char *end = memchr(q, ' ', req + line - q);
    if (!end) end = req + line;
    size_t kl = strlen(key);
    for (const char *p = q + 1; p < end;) {
        const char *amp = memchr(p, '&', (size_t)(end - p));
        const char *stop = amp ? amp : end;
        if ((size_t)(stop - p) > kl && !memcmp(p, key, kl) && p[kl] == '=') {
            size_t len = (size_t)(stop - p) - kl - 1;
            if (len == 0 || len >= cap) return -1;
            for (size_t i = 0; i < len; i++) {
                char c = p[kl + 1 + i];
                if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return -1;
            }
            memcpy(out, p + kl + 1, len);
            out[len] = 0;
            return 1;
        }
        p = stop + 1;
    }
    return 0;
}

size_t http_head(char *out, size_t cap, int code, const char *type, long length, const char *extra) {
    char len[48] = "";
    if (length >= 0) snprintf(len, sizeof len, "Content-Length: %ld\r\n", length);
    int n = snprintf(out, cap, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\n%s%sCache-Control: no-store\r\nConnection: close\r\n\r\n",
                     code, reason(code), type, len, extra ? extra : "");
    return n < 0 || (size_t)n >= cap ? 0 : (size_t)n;
}

int http_admit(int *resync, int key, uint64_t age_us) {
    if (key) { *resync = 0; return 1; }
    if (age_us > HTTP_STALE_US) *resync = 1;
    return !*resync;
}

void http_au_head(uint8_t out[HTTP_AU_HEAD], size_t n, int key, int hevc, uint32_t pts_ms) {
    out[0] = (uint8_t)(n >> 24); out[1] = (uint8_t)(n >> 16); out[2] = (uint8_t)(n >> 8); out[3] = (uint8_t)n;
    out[4] = (uint8_t)((key ? HTTP_AU_KEY : 0) | (hevc ? HTTP_AU_HEVC : 0));
    out[5] = (uint8_t)(pts_ms >> 24); out[6] = (uint8_t)(pts_ms >> 16); out[7] = (uint8_t)(pts_ms >> 8); out[8] = (uint8_t)pts_ms;
}

// SPDX-License-Identifier: AGPL-3.0-or-later
/* The browser side of Screen Cast over the network: a page (viewer.html, built in as viewer.c) and the liveview stream
 * as plain HTTP, so a phone's browser needs nothing installed, and the same over TLS on a second port (tls.h), where
 * a browser may use WebCodecs. No authentication: the caller only lets the local network in (net_peer_local).
 *
 *   GET /                 the page
 *   GET /stream           200, no length, until either side closes: records of
 *                         u32 length, u8 flags (bit 0: the unit starts with its parameter sets and an
 *                         IDR frame; bit 1: HEVC, else H.264), u32 pts_ms, one Annex-B access unit; the
 *                         first is an IDR frame. A page reads the codec from the first flags byte
 *   GET /ping             {"us": the bridge's CLOCK_MONOTONIC in microseconds}: the pts of /stream records is that clock in
 *                         milliseconds (when the picture reached the bridge), so a page can measure its latency
 *   GET /status           JSON about the bridge (status.h); /stream?source=liveview|hevc picks the video source
 *   GET /tls.json         {"https": port, "ca": sha256 of the CA certificate as hex}, {"https": 0} when TLS is off
 *   GET /ca               how to make a phone trust this goggles' certificate authority (trust.html)
 *   GET /ca.crt           the CA certificate (DER)
 *   GET /ca.mobileconfig  the same as an Apple configuration profile
 *   POST /control         change the encoder or stop the bridge (control.h); the only POST, and only by POST
 */
#ifndef TG_SCREENCAST_HTTP_H
#define TG_SCREENCAST_HTTP_H

#include <stddef.h>
#include <stdint.h>

#define HTTP_REQUEST_MAX 2048
#define HTTP_AU_HEAD 9
#define HTTP_AU_KEY 1
#define HTTP_AU_HEVC 2
#define HTTP_SNDBUF_BYTES (48 * 1024)

typedef enum { HTTP_BAD, HTTP_METHOD, HTTP_PAGE, HTTP_STREAM, HTTP_PING, HTTP_STATUS, HTTP_TLS_INFO, HTTP_CA_PAGE, HTTP_CA_CERT, HTTP_CA_PROFILE, HTTP_CONTROL, HTTP_NOT_FOUND } http_route_t;

/* The bytes of a request read so far: 1 when its head is complete (the route in *r), 0 when more is needed, -1 when
 * it is too large. */
int http_request(const char *req, size_t n, http_route_t *r);
/* The value of key in the request line's query, in out: 1; 0 when the key is absent; -1 when its value is empty, too
 * long for cap or has anything but lowercase letters, digits and dashes. */
int http_query(const char *req, size_t n, const char *key, char *out, size_t cap);
/* A response head: Content-Length when length >= 0, else the body ends when the connection closes. extra is more
 * header lines, each ending in CRLF, or NULL. Returns its size, 0 when cap is too small. */
size_t http_head(char *out, size_t cap, int code, const char *type, long length, const char *extra);
void http_au_head(uint8_t out[HTTP_AU_HEAD], size_t n, int key, int hevc, uint32_t pts_ms);

#define HTTP_STALE_US 100000ull

/* Whether the writer sends an access unit that is age_us old: one older than HTTP_STALE_US is dropped, and so is
 * everything after it until the next key unit (*resync), which is sent however old it is. */
int http_admit(int *resync, int key, uint64_t age_us);

extern const char viewer_html[];
extern const size_t viewer_html_len;
extern const char trust_html[];
extern const size_t trust_html_len;

#endif

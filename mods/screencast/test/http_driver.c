// SPDX-License-Identifier: AGPL-3.0-or-later
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "../bridge/http.h"
#include "../bridge/net.h"

#define CHECK(c) do { if (!(c)) { printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static int route(const char *req) {
    http_route_t r = HTTP_BAD;
    int done = http_request(req, strlen(req), &r);
    return done == 1 ? (int)r : done == 0 ? -100 : -200;
}

static uint32_t ip(const char *s) {
    struct in_addr a;
    CHECK(inet_pton(AF_INET, s, &a) == 1);
    return ntohl(a.s_addr);
}

int main(void) {
    CHECK(route("GET / HTTP/1.1\r\nHost: x\r\n\r\n") == HTTP_PAGE);
    CHECK(route("GET /index.html HTTP/1.1\r\n\r\n") == HTTP_PAGE);
    CHECK(route("GET /?x=1 HTTP/1.1\r\n\r\n") == HTTP_PAGE);
    CHECK(route("GET /stream HTTP/1.1\r\nAccept: */*\r\n\r\n") == HTTP_STREAM);
    CHECK(route("GET /stream?t=1 HTTP/1.1\r\n\r\n") == HTTP_STREAM);
    CHECK(route("GET /streams HTTP/1.1\r\n\r\n") == HTTP_NOT_FOUND);
    CHECK(route("GET /favicon.ico HTTP/1.1\r\n\r\n") == HTTP_NOT_FOUND);
    CHECK(route("POST /stream HTTP/1.1\r\n\r\n") == HTTP_METHOD);
    CHECK(route("POST /control?stop=1 HTTP/1.1\r\nContent-Length: 0\r\n\r\n") == HTTP_CONTROL);
    CHECK(route("POST /control HTTP/1.1\r\n\r\n") == HTTP_CONTROL);
    CHECK(route("GET /control?stop=1 HTTP/1.1\r\n\r\n") == HTTP_METHOD);
    CHECK(route("POST /controls HTTP/1.1\r\n\r\n") == HTTP_METHOD);
    CHECK(route("POST http://x/control HTTP/1.1\r\n\r\n") == HTTP_BAD);
    CHECK(route("PUT /control HTTP/1.1\r\n\r\n") == HTTP_METHOD);
    CHECK(route("GET /tls.json HTTP/1.1\r\n\r\n") == HTTP_TLS_INFO);
    CHECK(route("GET /ping?x=1 HTTP/1.1\r\n\r\n") == HTTP_PING);
    CHECK(route("GET /status HTTP/1.1\r\n\r\n") == HTTP_STATUS);
    CHECK(route("GET /status?x=1 HTTP/1.1\r\n\r\n") == HTTP_STATUS);
    CHECK(route("GET /statuses HTTP/1.1\r\n\r\n") == HTTP_NOT_FOUND);
    CHECK(route("GET /ca HTTP/1.1\r\n\r\n") == HTTP_CA_PAGE);
    CHECK(route("GET /ca.crt HTTP/1.1\r\n\r\n") == HTTP_CA_CERT);
    CHECK(route("GET /ca.mobileconfig?v=2 HTTP/1.1\r\n\r\n") == HTTP_CA_PROFILE);
    CHECK(route("GET /ca.pem HTTP/1.1\r\n\r\n") == HTTP_NOT_FOUND);
    CHECK(route("GET /tls HTTP/1.1\r\n\r\n") == HTTP_NOT_FOUND);
    CHECK(route("GET http://x/ HTTP/1.1\r\n\r\n") == HTTP_BAD);
    CHECK(route("GET /") == -100);
    CHECK(route("GET /stream HTTP/1.1\r\nHost: x\r\n") == -100);
    CHECK(route("GET /\r\n\r\n") == HTTP_BAD);
    char big[HTTP_REQUEST_MAX + 1];
    memset(big, 'a', sizeof big - 1);
    big[sizeof big - 1] = 0;
    CHECK(route(big) == -200);
    puts("routes: page, stream, status, TLS info, CA downloads, control (POST only), 404, 405, 400, incomplete, too large");

    char v[24];
    const char *r1 = "GET /stream?source=hevc-2 HTTP/1.1\r\nHost: x\r\n\r\n";
    CHECK(http_query(r1, strlen(r1), "source", v, sizeof v) == 1 && !strcmp(v, "hevc-2"));
    const char *r2 = "GET /stream?t=1&source=liveview&x=2 HTTP/1.1\r\n\r\n";
    CHECK(http_query(r2, strlen(r2), "source", v, sizeof v) == 1 && !strcmp(v, "liveview"));
    const char *r3 = "GET /stream HTTP/1.1\r\nX: ?source=hevc\r\n\r\n";
    CHECK(http_query(r3, strlen(r3), "source", v, sizeof v) == 0);
    const char *r4 = "GET /stream?sources=hevc HTTP/1.1\r\n\r\n";
    CHECK(http_query(r4, strlen(r4), "source", v, sizeof v) == 0);
    const char *r5 = "GET /stream?source=HEVC HTTP/1.1\r\n\r\n";
    CHECK(http_query(r5, strlen(r5), "source", v, sizeof v) == -1);
    const char *r6 = "GET /stream?source= HTTP/1.1\r\n\r\n";
    CHECK(http_query(r6, strlen(r6), "source", v, sizeof v) == -1);
    const char *r7 = "GET /stream?source=aaaaaaaaaaaaaaaaaaaaaaaaaaaa HTTP/1.1\r\n\r\n";
    CHECK(http_query(r7, strlen(r7), "source", v, sizeof v) == -1);
    const char *r8 = "GET /stream?source=%68evc HTTP/1.1\r\n\r\n";
    CHECK(http_query(r8, strlen(r8), "source", v, sizeof v) == -1);
    puts("query: source value, absent, malformed");

    char h[256];
    size_t n = http_head(h, sizeof h, 200, "text/html", 12, NULL);
    CHECK(n && n == strlen(h));
    CHECK(strstr(h, "HTTP/1.1 200 OK\r\n") == h && strstr(h, "Content-Length: 12\r\n") && strstr(h, "Connection: close\r\n\r\n"));
    n = http_head(h, sizeof h, 200, "application/octet-stream", -1, NULL);
    CHECK(n && !strstr(h, "Content-Length") && strstr(h, "Content-Type: application/octet-stream\r\n"));
    CHECK(strstr(h, "Cache-Control: no-store\r\n"));
    CHECK(http_head(h, 20, 200, "text/html", 1, NULL) == 0);
    n = http_head(h, sizeof h, 503, "text/plain", 0, NULL);
    CHECK(strstr(h, "503 Service Unavailable"));
    n = http_head(h, sizeof h, 200, "application/x-x509-ca-cert", 5, "Content-Disposition: attachment; filename=\"a.crt\"\r\n");
    CHECK(n && n == strlen(h) && strstr(h, "Content-Length: 5\r\nContent-Disposition: attachment; filename=\"a.crt\"\r\nCache-Control: no-store\r\n"));
    CHECK(strstr(h, "\r\n\r\n") == h + n - 4);
    CHECK(http_head(h, 120, 200, "application/x-x509-ca-cert", 5, "Content-Disposition: attachment; filename=\"a-long-name.crt\"\r\n") == 0);
    puts("heads: with and without a length, extra headers, too small");

    uint8_t au[HTTP_AU_HEAD];
    http_au_head(au, 0x01020304, 1, 0, 0xa0b0c0d0);
    const uint8_t want[] = { 1, 2, 3, 4, 1, 0xa0, 0xb0, 0xc0, 0xd0 };
    CHECK(!memcmp(au, want, sizeof want));
    http_au_head(au, 5, 0, 0, 0);
    CHECK(au[4] == 0);
    http_au_head(au, 5, 1, 1, 0);
    CHECK(au[4] == 3);
    http_au_head(au, 5, 0, 1, 0);
    CHECK(au[4] == 2);
    puts("unit head: length, key, codec, pts");

    int rs = 0;
    CHECK(http_admit(&rs, 1, 0) && http_admit(&rs, 0, 50000) && !rs);
    CHECK(!http_admit(&rs, 0, HTTP_STALE_US + 1) && rs);
    CHECK(!http_admit(&rs, 0, 0) && rs);
    CHECK(http_admit(&rs, 1, 900000) && !rs && http_admit(&rs, 0, 0));
    puts("stale units: dropped until the next key unit");

    CHECK(viewer_html_len == strlen(viewer_html) && viewer_html_len > 1000);
    CHECK(!strncmp(viewer_html, "<!doctype html>", 15) && strstr(viewer_html, "/stream"));
    CHECK(trust_html_len == strlen(trust_html) && trust_html_len > 1000);
    CHECK(!strncmp(trust_html, "<!doctype html>", 15) && strstr(trust_html, "/tls.json") && strstr(trust_html, "/ca.crt") && strstr(trust_html, "/ca.mobileconfig"));
    puts("pages built in");

    CHECK(net_addr_local(ip("127.0.0.1")) && net_addr_local(ip("10.1.2.3")) && net_addr_local(ip("192.168.4.50")));
    CHECK(net_addr_local(ip("172.16.0.1")) && net_addr_local(ip("172.31.255.255")) && net_addr_local(ip("169.254.1.1")));
    CHECK(!net_addr_local(ip("172.15.0.1")) && !net_addr_local(ip("172.32.0.1")) && !net_addr_local(ip("8.8.8.8")));
    CHECK(!net_addr_local(ip("192.169.0.1")) && !net_addr_local(ip("169.255.0.1")) && !net_addr_local(ip("100.64.0.1")));
    int ls = net_listen("127.0.0.1", 0, NULL, 0);
    CHECK(ls >= 0);
    struct sockaddr_in a;
    socklen_t al = sizeof a;
    CHECK(getsockname(ls, (struct sockaddr *)&a, &al) == 0);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int c = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(connect(c, (struct sockaddr *)&a, sizeof a) == 0);
    int s = net_accept(ls);
    CHECK(s >= 0 && net_peer_local(s));
    close(c); close(s); close(ls);
    puts("local networks: private ranges only");
    return 0;
}

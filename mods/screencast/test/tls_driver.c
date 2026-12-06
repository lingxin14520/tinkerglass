// SPDX-License-Identifier: AGPL-3.0-or-later
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "../bridge/tls.h"

#define BIG_BYTES (1024 * 1024)
#define PIECE 7000

static uint32_t ip_of(const char *s) {
    struct in_addr a;
    if (inet_pton(AF_INET, s, &a) != 1) {
        printf("bad address %s\n", s);
        exit(2);
    }
    return ntohl(a.s_addr);
}

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static int ca_mode(const char *dir, long days, int profile) {
    tls_ca_t ca;
    char err[200], fp[TLS_FINGERPRINT_HEX];
    int created = 0;
    if (tls_ca_open(dir, time(NULL) + days * 86400, &ca, &created, err, sizeof err) < 0) {
        printf("error: %s\n", err);
        return 1;
    }
    if (profile) {
        char out[4096];
        size_t n = tls_ca_profile(&ca, out, sizeof out);
        if (!n) {
            puts("error: no profile");
            return 1;
        }
        fwrite(out, 1, n, stdout);
        return 0;
    }
    tls_ca_fingerprint(&ca, fp);
    printf("created=%d fp=%s\n", created, fp);
    return 0;
}

static int send_head(tls_conn_t *c, long length) {
    char head[160];
    int n = length < 0 ? snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n")
                       : snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Length: %ld\r\nConnection: close\r\n\r\n", length);
    return tls_send(c, head, (size_t)n, 1000);
}

static void respond(tls_conn_t *c, int fd, const char *path, int i) {
    if (!strcmp(path, "/hello")) {
        int ok = send_head(c, 5) == 0 && tls_send(c, "hello", 5, 1000) == 0 && tls_flush(c, 1000) == 0;
        printf("%d: GET /hello: %s\n", i, ok ? "sent" : "failed");
    } else if (!strcmp(path, "/big")) {
        static uint8_t piece[PIECE];
        int ok = send_head(c, BIG_BYTES) == 0;
        for (size_t at = 0; ok && at < BIG_BYTES; at += PIECE) {
            size_t n = BIG_BYTES - at < PIECE ? BIG_BYTES - at : PIECE;
            for (size_t k = 0; k < n; k++) piece[k] = (uint8_t)((at + k) * 31 + ((at + k) >> 8));
            ok = tls_send(c, piece, n, 3000) == 0;
        }
        ok = ok && tls_flush(c, 3000) == 0;
        printf("%d: GET /big: %s\n", i, ok ? "sent" : "failed");
    } else if (!strcmp(path, "/gone")) {
        int ok = send_head(c, -1) == 0 && tls_send(c, "x", 1, 1000) == 0 && tls_flush(c, 1000) == 0;
        uint64_t end = now_ms() + 3000;
        ssize_t r = 1;
        while (ok && r > 0 && now_ms() < end) {
            struct pollfd pf = { fd, POLLIN, 0 };
            char in[256];
            if (poll(&pf, 1, 20) > 0) r = tls_recv(c, in, sizeof in, 500);
        }
        printf("%d: GET /gone: %s\n", i, !ok ? "failed" : r <= 0 ? "peer gone" : "peer still there");
    } else if (!strcmp(path, "/stall")) {
        static uint8_t piece[65536];
        uint64_t t0 = now_ms();
        unsigned long long sent = 0;
        int bad = send_head(c, -1) != 0 || tls_flush(c, 300) != 0;
        while (!bad && sent < (256ull << 20)) {
            bad = tls_send(c, piece, sizeof piece, 300) != 0;
            if (!bad) sent += sizeof piece;
        }
        printf("%d: GET /stall: %s after %llu ms\n", i, bad ? "stalled" : "never stalled", (unsigned long long)(now_ms() - t0));
    } else {
        printf("%d: GET %s: unknown\n", i, path);
    }
}

static void handle(const tls_server_t *s, int fd, int i) {
    char err[200];
    tls_conn_t *c = tls_accept(s, fd, 3000, NULL, err, sizeof err);
    if (!c) {
        printf("%d: handshake: %s\n", i, err);
        return;
    }
    char req[1024];
    size_t n = 0;
    while (n < sizeof req - 1) {
        ssize_t r = tls_recv(c, req + n, sizeof req - 1 - n, 1500);
        if (r <= 0) break;
        n += (size_t)r;
        req[n] = 0;
        if (strstr(req, "\r\n\r\n")) break;
    }
    req[n] = 0;
    char path[128] = "";
    if (sscanf(req, "GET %127s", path) == 1) {
        respond(c, fd, path, i);
    } else {
        printf("%d: handshake: ok, no request\n", i);
    }
    tls_close(c, 500);
}

static int serve_mode(const char *dir, const char *ip, int connections) {
    tls_server_t s;
    char err[200];
    uint32_t a = ip_of(ip);
    int created = tls_server_open(&s, dir, &a, 1, err, sizeof err);
    if (created < 0) {
        printf("refused: %s\n", err);
        return 3;
    }
    int ls = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t al = sizeof addr;
    if (ls < 0 || setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one) < 0 || bind(ls, (struct sockaddr *)&addr, sizeof addr) < 0 ||
        listen(ls, 8) < 0 || getsockname(ls, (struct sockaddr *)&addr, &al) < 0) {
        puts("cannot listen");
        return 1;
    }
    printf("port=%d created=%d\n", ntohs(addr.sin_port), created);
    for (int i = 1; i <= connections; i++) {
        int fd = accept(ls, NULL, NULL);
        if (fd < 0) return 1;
        handle(&s, fd, i);
        close(fd);
    }
    return 0;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    alarm(120);
    if (argc == 4 && !strcmp(argv[1], "ca")) return ca_mode(argv[2], atol(argv[3]), 0);
    if (argc == 3 && !strcmp(argv[1], "profile")) return ca_mode(argv[2], 0, 1);
    if (argc == 5 && !strcmp(argv[1], "serve")) return serve_mode(argv[2], argv[3], atoi(argv[4]));
    fprintf(stderr, "usage: %s ca DIR DAYS | profile DIR | serve DIR IP CONNECTIONS\n", argv[0]);
    return 2;
}

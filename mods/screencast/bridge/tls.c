// SPDX-License-Identifier: AGPL-3.0-or-later
#define _GNU_SOURCE
#include "tls.h"

#include <bearssl.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>

struct tls_conn {
    br_ssl_server_context sc;
    br_sslio_context io;
    br_x509_certificate chain[1];
    br_ec_private_key key;
    int fd;
    int stall_ms;
    uint64_t deadline_us;
    const volatile sig_atomic_t *stop;
    uint8_t buf[BR_SSL_BUFSIZE_BIDI];
};

static const volatile sig_atomic_t never;

static uint64_t mono_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

static int io_read(void *ctx, unsigned char *buf, size_t len) {
    tls_conn_t *c = ctx;
    for (;;) {
        ssize_t r = recv(c->fd, buf, len, MSG_DONTWAIT);
        if (r > 0) return (int)r;
        if (r == 0) return -1;
        if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) return -1;
        uint64_t t = mono_us();
        if (t >= c->deadline_us || *c->stop) return -1;
        struct pollfd pf = { c->fd, POLLIN, 0 };
        poll(&pf, 1, (int)((c->deadline_us - t) / 1000) + 1);
    }
}

static int io_write(void *ctx, const unsigned char *buf, size_t len) {
    tls_conn_t *c = ctx;
    uint64_t deadline = mono_us() + (uint64_t)c->stall_ms * 1000u;
    for (;;) {
        ssize_t w = send(c->fd, buf, len, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (w > 0) return (int)w;
        if (w < 0 && errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) return -1;
        uint64_t t = mono_us();
        if (t >= deadline || *c->stop) return -1;
        struct pollfd pf = { c->fd, POLLOUT, 0 };
        poll(&pf, 1, (int)((deadline - t) / 1000) + 1);
    }
}

static void profile(tls_conn_t *c) {
    static const uint16_t suites[] = { BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256 };
    br_ssl_server_zero(&c->sc);
    br_ssl_engine_set_versions(&c->sc.eng, BR_TLS12, BR_TLS12);
    br_ssl_engine_set_suites(&c->sc.eng, suites, 1);
    br_ssl_engine_set_ec(&c->sc.eng, &br_ec_p256_m31);
    br_ssl_server_set_single_ec(&c->sc, c->chain, 1, &c->key, BR_KEYTYPE_SIGN, 0, &br_ec_p256_m31, &br_ecdsa_i31_sign_asn1);
    br_ssl_engine_set_hash(&c->sc.eng, br_sha256_ID, &br_sha256_vtable);
    br_ssl_engine_set_prf_sha256(&c->sc.eng, &br_tls12_sha256_prf);
    br_ssl_engine_set_aes_ctr(&c->sc.eng, &br_aes_ct64_ctr_vtable);
    br_ssl_engine_set_ghash(&c->sc.eng, &br_ghash_ctmul64);
    br_ssl_engine_set_gcm(&c->sc.eng, &br_sslrec_in_gcm_vtable, &br_sslrec_out_gcm_vtable);
    br_ssl_engine_add_flags(&c->sc.eng, BR_OPT_NO_RENEGOTIATION);
}

static void failure(int err, char *out, size_t n) {
    if (err >= BR_ERR_RECV_FATAL_ALERT && err < BR_ERR_RECV_FATAL_ALERT + 256) snprintf(out, n, "the browser refused the connection (alert %d)", err - BR_ERR_RECV_FATAL_ALERT);
    else if (err >= BR_ERR_SEND_FATAL_ALERT && err < BR_ERR_SEND_FATAL_ALERT + 256) snprintf(out, n, "no protocol or cipher suite in common with the browser (sent alert %d)", err - BR_ERR_SEND_FATAL_ALERT);
    else if (err == BR_ERR_IO) snprintf(out, n, "the connection closed or stalled");
    else snprintf(out, n, "TLS error %d", err);
}

static void release(tls_conn_t *c) {
    volatile uint8_t *p = (volatile uint8_t *)c;
    for (size_t i = 0; i < sizeof *c; i++) p[i] = 0;
    free(c);
}

int tls_server_open(tls_server_t *s, const char *dir, const uint32_t *ips, size_t nips, char *err, size_t n) {
    time_t now = tls_clock(time(NULL));
    int created = 0;
    if (tls_ca_open(dir, now, &s->ca, &created, err, n) < 0) return -1;
    if (tls_leaf_issue(&s->ca, ips, nips, now, &s->leaf) < 0) {
        snprintf(err, n, "cannot issue a certificate for the goggles' address (not a private network address?)");
        return -1;
    }
    return created;
}

tls_conn_t *tls_accept(const tls_server_t *s, int fd, int timeout_ms, const volatile sig_atomic_t *stop, char *err, size_t n) {
    tls_conn_t *c = calloc(1, sizeof *c);
    if (!c) {
        snprintf(err, n, "out of memory");
        return NULL;
    }
    c->fd = fd;
    c->stop = stop ? stop : &never;
    c->stall_ms = timeout_ms;
    c->chain[0].data = (unsigned char *)s->leaf.cert;
    c->chain[0].data_len = s->leaf.cert_n;
    c->key.curve = BR_EC_secp256r1;
    c->key.x = (unsigned char *)s->leaf.key;
    c->key.xlen = TLS_KEY_BYTES;
    profile(c);
    br_ssl_engine_set_buffer(&c->sc.eng, c->buf, sizeof c->buf, 1);
    if (!br_ssl_server_reset(&c->sc)) {
        snprintf(err, n, "cannot start TLS (no random numbers?)");
        release(c);
        return NULL;
    }
    br_sslio_init(&c->io, &c->sc.eng, io_read, c, io_write, c);
    c->deadline_us = mono_us() + (uint64_t)timeout_ms * 1000u;
    if (br_sslio_flush(&c->io) < 0) {
        failure(br_ssl_engine_last_error(&c->sc.eng), err, n);
        release(c);
        return NULL;
    }
    return c;
}

ssize_t tls_recv(tls_conn_t *c, void *buf, size_t n, int timeout_ms) {
    c->deadline_us = mono_us() + (uint64_t)timeout_ms * 1000u;
    int r = br_sslio_read(&c->io, buf, n);
    if (r > 0) return r;
    return br_ssl_engine_last_error(&c->sc.eng) == BR_ERR_OK ? 0 : -1;
}

int tls_send(tls_conn_t *c, const void *buf, size_t n, int stall_ms) {
    c->stall_ms = stall_ms;
    return br_sslio_write_all(&c->io, buf, n) < 0 ? -1 : 0;
}

int tls_flush(tls_conn_t *c, int stall_ms) {
    c->stall_ms = stall_ms;
    return br_sslio_flush(&c->io) < 0 ? -1 : 0;
}

void tls_close(tls_conn_t *c, int timeout_ms) {
    if (!c) return;
    c->stall_ms = timeout_ms;
    c->deadline_us = mono_us() + (uint64_t)timeout_ms * 1000u;
    br_sslio_close(&c->io);
    release(c);
}

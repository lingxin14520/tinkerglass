// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef TG_SCREENCAST_TLS_H
#define TG_SCREENCAST_TLS_H

#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include "tls_cert.h"

typedef struct {
    tls_ca_t ca;
    tls_leaf_t leaf;
} tls_server_t;

typedef struct tls_conn tls_conn_t;

int tls_server_open(tls_server_t *s, const char *dir, const uint32_t *ips, size_t nips, char *err, size_t n);
tls_conn_t *tls_accept(const tls_server_t *s, int fd, int timeout_ms, const volatile sig_atomic_t *stop, char *err, size_t n);
ssize_t tls_recv(tls_conn_t *c, void *buf, size_t n, int timeout_ms);
int tls_send(tls_conn_t *c, const void *buf, size_t n, int stall_ms);
int tls_flush(tls_conn_t *c, int stall_ms);
void tls_close(tls_conn_t *c, int timeout_ms);

#endif

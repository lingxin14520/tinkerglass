// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef TG_SCREENCAST_TLS_CERT_H
#define TG_SCREENCAST_TLS_CERT_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define TLS_DER_MAX 768
#define TLS_KEY_BYTES 32
#define TLS_POINT_BYTES 65
#define TLS_FINGERPRINT_HEX 65

typedef struct {
    uint8_t key[TLS_KEY_BYTES];
    uint8_t point[TLS_POINT_BYTES];
    uint8_t cert[TLS_DER_MAX];
    size_t cert_n;
} tls_ca_t;

typedef struct {
    uint8_t key[TLS_KEY_BYTES];
    uint8_t cert[TLS_DER_MAX];
    size_t cert_n;
} tls_leaf_t;

time_t tls_clock(time_t wall);
int tls_random(void *buf, size_t n);
int tls_ca_open(const char *dir, time_t now, tls_ca_t *ca, int *created, char *err, size_t n);
int tls_ip_permitted(uint32_t ip);
int tls_leaf_issue(const tls_ca_t *ca, const uint32_t *ips, size_t nips, time_t now, tls_leaf_t *leaf);
void tls_ca_fingerprint(const tls_ca_t *ca, char hex[TLS_FINGERPRINT_HEX]);
size_t tls_ca_profile(const tls_ca_t *ca, char *out, size_t cap);

#endif

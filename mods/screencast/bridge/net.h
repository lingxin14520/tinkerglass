// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef TG_SCREENCAST_NET_H
#define TG_SCREENCAST_NET_H

#include <stddef.h>
#include <stdint.h>

int net_listen(int port, char *err, size_t n);
int net_accept(int ls);
/* a small send buffer, so a slow link backs up into the bridge (which drops to the next key frame) and not into the kernel */
void net_set_sndbuf(int fd, int bytes);
/* 1 when the peer of a connection is on a local network: loopback, private (10/8, 172.16/12, 192.168/16) or link-local. */
int net_peer_local(int fd);
/* the same for an IPv4 address in host byte order */
int net_addr_local(uint32_t ip);
int net_discovery_open(int udp_port, char *err, size_t n);
void net_discovery_handle(int fd, int tcp_port);

#endif

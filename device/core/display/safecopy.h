/*
 * Kernel-safe memory copy for reading volatile dmabuf / frame-descriptor pointers
 * without risking SIGSEGV if dji_glasses unmaps or frees them mid-read.
 * Uses a private non-blocking pipe so the kernel's copy_from_user() returns EFAULT
 * cleanly instead of raising signal 11.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef TG_DISPLAY_SAFECOPY_H
#define TG_DISPLAY_SAFECOPY_H

#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <sys/syscall.h>
#include <unistd.h>

typedef struct {
    int fd[2];
} safe_copy_ctx;

static inline void safe_copy_init(safe_copy_ctx *c) {
    c->fd[0] = c->fd[1] = -1;
}

static inline void safe_copy_close(safe_copy_ctx *c) {
    if (c->fd[0] >= 0) close(c->fd[0]);
    if (c->fd[1] >= 0) close(c->fd[1]);
    c->fd[0] = c->fd[1] = -1;
}

static inline int safe_copy_open(safe_copy_ctx *c) {
    if (c->fd[0] >= 0 && c->fd[1] >= 0) return 0;
    safe_copy_close(c);
#ifdef __NR_pipe2
    if (syscall(__NR_pipe2, c->fd, O_CLOEXEC | O_NONBLOCK) == 0) return 0;
#else
    if (pipe(c->fd) == 0) {
        fcntl(c->fd[0], F_SETFD, FD_CLOEXEC);
        fcntl(c->fd[1], F_SETFD, FD_CLOEXEC);
        fcntl(c->fd[0], F_SETFL, O_NONBLOCK);
        fcntl(c->fd[1], F_SETFL, O_NONBLOCK);
        return 0;
    }
#endif
    c->fd[0] = c->fd[1] = -1;
    return -1;
}

/* Copy `len` bytes from `src` to `dst`. Returns 0 on full copy, -1 on fault/error. */
static inline int safe_copy(safe_copy_ctx *c, void *dst, const void *src, size_t len) {
    if (!len) return 0;
    if (!dst || !src || (unsigned long)src < 4096UL) return -1;
    if (safe_copy_open(c) < 0) return -1;
    const unsigned char *sp = (const unsigned char *)src;
    unsigned char *dp = (unsigned char *)dst;
    size_t done = 0;
    while (done < len) {
        size_t chunk = len - done;
        if (chunk > 16384u) chunk = 16384u;
        ssize_t w;
        do {
            w = (ssize_t)syscall(__NR_write, c->fd[1], sp + done, chunk);
        } while (w < 0 && errno == EINTR);
        if (w <= 0) {
            if (errno != EFAULT) safe_copy_close(c);
            return -1;
        }
        size_t got = 0;
        while (got < (size_t)w) {
            ssize_t r;
            do {
                r = (ssize_t)syscall(__NR_read, c->fd[0], dp + done + got, (size_t)w - got);
            } while (r < 0 && errno == EINTR);
            if (r <= 0) {
                safe_copy_close(c);
                return -1;
            }
            got += (size_t)r;
        }
        done += (size_t)w;
    }
    return 0;
}

#endif

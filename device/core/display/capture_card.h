/* Screenshot fallback for a visible Tinkerglass card. The app publishes a
 * premultiplied BGRA snapshot independently of the stock scanout buffer.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef TG_CAPTURE_CARD_H
#define TG_CAPTURE_CARD_H
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include "tg_popup.h"

typedef struct { int x, y, w, h; uint32_t *pixels; } capture_card;

/* Read via the pinned fd. Reject short reads and frames changing under us.
 * Never index the shared mapping using geometry supplied after popup_map. */
static inline int capture_read(int fd, capture_card c, int width, int height) {
    if (!c.pixels || c.w <= 0 || c.h <= 0 || c.x < 0 || c.y < 0 ||
        c.w > width || c.h > height || c.x > width - c.w || c.y > height - c.h) return 0;
    tg_popup_hdr before, after;
    if (pread(fd, &before, sizeof before, 0) != (ssize_t)sizeof before ||
        before.magic != TG_POPUP_MAGIC || !before.seq || (before.seq & 1) ||
        before.w != c.w || before.h != c.h || before.x != c.x || before.y != c.y) return 0;
    size_t bytes = (size_t)c.w * c.h * sizeof(uint32_t);
    if (pread(fd, c.pixels, bytes, sizeof before) != (ssize_t)bytes) return 0;
    return pread(fd, &after, sizeof after, 0) == (ssize_t)sizeof after &&
           before.seq == after.seq && after.magic == before.magic &&
           after.x == c.x && after.y == c.y && after.w == c.w && after.h == c.h;
}

/* Avoid phase-locking with periodic repaints. Limit worker sleep to
 * 55 ms total and never return pixels from a torn publication. */
static inline int capture_stable(int fd, capture_card c, int width, int height,
                                 void (*wait_ms)(unsigned)) {
    static const unsigned delays[] = { 2, 3, 5, 7, 10, 12, 16 };
    if (capture_read(fd, c, width, height)) return 1;
    for (size_t i = 0; i < sizeof delays / sizeof delays[0]; i++) {
        wait_ms(delays[i]);
        if (capture_read(fd, c, width, height)) return 1;
    }
    return 0;
}

/* Opaque text and icons act as landmarks. When the card is already in the
 * scanout, leave translucent surfaces alone so they do not darken twice. */
static inline int capture_present(const uint32_t *frame, int stride, capture_card c) {
    size_t opaque = 0, same = 0;
    for (int y = 0; y < c.h; y++) {
        const uint32_t *s = c.pixels + (size_t)y * c.w;
        const uint32_t *d = frame + (size_t)(y + c.y) * stride + c.x;
        for (int x = 0; x < c.w; x++) {
            if ((s[x] >> 24) != 255) continue;
            opaque++;
            if (((s[x] ^ d[x]) & 0xffffffu) == 0) same++;
        }
    }
    return opaque && same * 10 >= opaque * 9;
}

/* Only operate on private capture memory, never on the live GUI or the
 * app's shared pixels. Compose before downsampling, including odd origins. */
static inline void capture_compose(uint32_t *frame, int stride, capture_card c, int present) {
    for (int y = 0; y < c.h; y++) {
        const uint32_t *s = c.pixels + (size_t)y * c.w;
        uint32_t *d = frame + (size_t)(y + c.y) * stride + c.x;
        for (int x = 0; x < c.w; x++) {
            unsigned a = s[x] >> 24;
            if (!a) continue;
            if (a == 255) { d[x] = s[x]; continue; }
            if (present) continue;
            uint32_t v = 0;
            for (int shift = 0; shift < 32; shift += 8) {
                unsigned channel = ((s[x] >> shift) & 255u) +
                    (((d[x] >> shift) & 255u) * (255 - a) + 127) / 255;
                v |= (channel > 255 ? 255u : channel) << shift;
            }
            d[x] = v;
        }
    }
}
#endif

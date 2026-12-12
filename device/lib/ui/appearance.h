/* SPDX-License-Identifier: AGPL-3.0-or-later
 * One atomic settings/appearance.bin, shared with host/web/src/lib/appearance.ts.
 * TGA1 | flags | reserved[3] | name[20] | subtitle[36] | optional RGBA | optional RGB.
 * No paths, actions or image codecs are supplied by the user. */
#ifndef TG_APPEARANCE_H
#define TG_APPEARANCE_H
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define TG_ART_ICON 1
#define TG_ART_PORTRAIT 2
#define TG_ART_REDUCED 4
#define TG_ART_ICON_BYTES (104 * 104 * 4)
#define TG_ART_W 316
#define TG_ART_H 730
#define TG_ART_RGB_BYTES (TG_ART_W * TG_ART_H * 3)

typedef struct {
    char magic[4];
    unsigned char flags, reserved[3];
    char name[20], subtitle[36];
} tg_art;
_Static_assert(sizeof(tg_art) == 64, "appearance format");

static inline int art_text(const char *s, size_t n) {
    if (!s[0] || s[0] == ' ') return 0;
    for (size_t i = 0; i < n; i++) {
        if (!s[i]) return 1;
        if (s[i] < 32 || s[i] > 126) return 0;  /* stock EwNewStringAnsi */
    }
    return 0;
}

static inline int art_read(const char *dir, tg_art *out, unsigned char *icon, unsigned char *rgb) {
    char path[640];
    int len = snprintf(path, sizeof path, "%s/appearance.bin", dir);
    if (len < 0 || (size_t)len >= sizeof path) return 0;
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return 0;
    struct stat st;
    tg_art a;
    int ok = !fstat(fd, &st) && S_ISREG(st.st_mode) && read(fd, &a, sizeof a) == sizeof a &&
        !memcmp(a.magic, "TGA1", 4) && !(a.flags & ~7u) &&
        art_text(a.name, sizeof a.name) && art_text(a.subtitle, sizeof a.subtitle);
    if (ok) {
        int extra = a.flags & TG_ART_ICON ? TG_ART_ICON_BYTES : 0;
        off_t total = 64 + extra + ((a.flags & TG_ART_PORTRAIT) ? TG_ART_RGB_BYTES : 0);
        ok = st.st_size == total;
        if (ok && icon && extra) ok = read(fd, icon, TG_ART_ICON_BYTES) == TG_ART_ICON_BYTES;
        if (ok && rgb && (a.flags & TG_ART_PORTRAIT))
            ok = pread(fd, rgb, TG_ART_RGB_BYTES, 64 + extra) == TG_ART_RGB_BYTES;
    }
    close(fd);
    if (ok) *out = a;
    return ok;
}
#endif

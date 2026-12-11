#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../safecopy.h"

int main(void) {
    safe_copy_ctx ctx;
    safe_copy_init(&ctx);

    /* 1. Valid multi-chunk copy (> 16 KiB) */
    size_t big = 40000;
    unsigned char *src = malloc(big), *dst = calloc(1, big);
    assert(src && dst);
    for (size_t i = 0; i < big; i++) src[i] = (unsigned char)((i * 37u + 13u) & 0xffu);
    assert(safe_copy(&ctx, dst, src, big) == 0);
    assert(memcmp(src, dst, big) == 0);
    free(src);
    free(dst);

    /* 2. NULL and low addresses return -1 without crashing */
    unsigned char buf[64];
    assert(safe_copy(&ctx, buf, NULL, sizeof buf) < 0);
    assert(safe_copy(&ctx, buf, (const void *)0x100, sizeof buf) < 0);

    /* 3. Unmapped / PROT_NONE pages return -1 without SIGSEGV */
    long pg = sysconf(_SC_PAGESIZE);
    assert(pg >= 4096);
    unsigned char *map = mmap(NULL, (size_t)pg * 2u, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(map != MAP_FAILED);
    memset(map, 0x5a, (size_t)pg);
    assert(mprotect(map + pg, (size_t)pg, PROT_NONE) == 0);

    /* Direct read of PROT_NONE fails safely */
    assert(safe_copy(&ctx, buf, map + pg, sizeof buf) < 0);
    /* Straddling valid -> PROT_NONE fails safely */
    assert(safe_copy(&ctx, buf, map + pg - 16, 32) < 0);
    /* Pipe remains clean and reusable for valid reads afterward */
    memset(buf, 0, sizeof buf);
    assert(safe_copy(&ctx, buf, map, sizeof buf) == 0);
    for (size_t i = 0; i < sizeof buf; i++) assert(buf[i] == 0x5a);

    assert(munmap(map, (size_t)pg * 2u) == 0);
    /* Unmapped address also fails safely */
    assert(safe_copy(&ctx, buf, map, sizeof buf) < 0);

    safe_copy_close(&ctx);
    puts("safecopy OK");
    return 0;
}

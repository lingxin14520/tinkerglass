/*
 * ANALOG row for the stock Select Aircraft list on Goggles 3 01.00.1600.
 * Adapted from tinkerglass-org/tinkerglass 7e2587e, mods/analog/aircraft_switch.c.
 * The row opens the existing channel app through the runtime launch queue.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <fcntl.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "tg.h"
#include "tg_request.h"

TG_MOD("analog");

#define BUILD_LINE TG_LABEL_ANALOG_BUILD   /* fw 01.00.1600 */

/* GOT slot of OnSetToSetUavType, relative to the tile class vtable. Relative
 * to a symbol because libew_gls.so is not linked at address 0. */
#define SET_GOT_FROM_VMT 0x2bb80
#define SLOT_SIZE 11
#define SLOT_AT   12

/* MxBindableMenuItemData */
#define TILE_VALUE 32    /* MxBindableMenuItemIndexedImageValue (picture) */
#define TILE_TITLE 128
#define TILE_IDENT 136   /* accessibility id */
#define TILE_TYPE  144
#define TILE_TYPE_UAV_SWITCH 0x17
typedef struct { void *obj; void *fn; } slot_t;   /* EW slot, by value */

typedef struct {
    void **ds_vmt;                  /* tile data source class vtable */
    void **set_slot;                /* GOT entry of the press setter */
    int   (*size)(void *ds);
    void *(*at)(void *ds, int index);
    void  (*set)(void *self, int index);
    void  *dismiss;                 /* stock "switch done, close menus" slot */
    const void *value_class;
    void *(*new_str)(const char *);
    void *(*share_str)(void *);
    void *(*new_obj)(const void *cls, long arg);
    void *(*copy_tile)(void *tile);
    void  (*post)(slot_t slot, void *sender);
} ew_syms_t;

static const tg_host *H;
static char g_launch[TG_REQUEST_PATH] = TG_PATH_RUN "/" TG_FILE_LAUNCH;
static ew_syms_t g_ew;
static int g_row = -1;              /* index of the ANALOG row last handed to the menu */

/* The hooks also run in host tests, where no loader ever sets H. */
#define NOTE(lvl, ...) do { if (H) TG_LOG(H, lvl, __VA_ARGS__); } while (0)

/* A completed request closes the menu only after the launch queue accepts it. */
static int request_analog(void)
{
    char path[TG_REQUEST_PATH];
    return tg_request_put(g_launch, "analog", "analog\n", 7, path, sizeof path) == 0;
}

/* ---- hooks (UI thread) -------------------------------------------------- */

/* Built anew for every list: EW garbage-collects strings and objects that no
 * live object refers to, so none may be cached here. */
static void *make_tile(void *ds)
{
    char *stock = g_ew.at(ds, 0);
    if (!stock || *(int32_t *)(stock + TILE_TYPE) != TILE_TYPE_UAV_SWITCH)
        return NULL;
    void *title = g_ew.new_str(TG_LABEL_ANALOG_AIRCRAFT);
    void *value = g_ew.new_obj(g_ew.value_class, 0);
    char *tile = title && value ? g_ew.copy_tile(stock) : NULL;
    if (!tile) return NULL;
    title = g_ew.share_str(title);
    *(void **)(tile + TILE_TITLE) = title;
    *(void **)(tile + TILE_IDENT) = title;
    *(void **)(tile + TILE_VALUE) = value;
    return tile;
}

static int hook_size(void *ds)
{
    int n = g_ew.size(ds);
    if (n <= 0) g_row = -1;
    return n > 0 ? n + 1 : n;
}

static void *hook_at(void *ds, int index)
{
    if (index != g_ew.size(ds)) return g_ew.at(ds, index);
    void *tile = make_tile(ds);
    g_row = tile ? index : -1;
    if (!tile) NOTE(TG_INFO, "no ANALOG row: tile not built");
    return tile;                     /* the radio group skips NULL */
}

static void hook_set(void *self, int index)
{
    if (g_row < 0 || index != g_row) {
        g_ew.set(self, index);
        return;
    }
    if (!request_analog()) {
        NOTE(TG_WARN, "ANALOG: channel app launch was refused");
        return;
    }
    g_ew.post((slot_t){ self, g_ew.dismiss }, self);
}

/* ---- install ------------------------------------------------------------ */

/* Vtable and GOT are RELRO: read-only after load, and left read-only. */
static int poke(void **slot, void *value)
{
    long page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0) return 0;
    uintptr_t ps = (uintptr_t)page_size;
    void *page = (void *)((uintptr_t)slot & ~(ps - 1));
    if (mprotect(page, ps, PROT_READ | PROT_WRITE) != 0) return 0;
    __atomic_store_n(slot, value, __ATOMIC_RELEASE);
    return mprotect(page, ps, PROT_READ) == 0;
}

static int install(const ew_syms_t *s)
{
    if (!s->ds_vmt || !s->set_slot || !s->size || !s->at || !s->set ||
        !s->dismiss || !s->value_class || !s->new_str || !s->share_str ||
        !s->new_obj || !s->copy_tile || !s->post) {
        NOTE(TG_WARN, "not installed: missing symbol");
        return 0;
    }
    void **size = &s->ds_vmt[SLOT_SIZE], **at = &s->ds_vmt[SLOT_AT];
    if (*size != (void *)s->size || *at != (void *)s->at ||
        *s->set_slot != (void *)s->set) {
        NOTE(TG_WARN, "not installed: unexpected class layout");
        return 0;
    }
    g_ew = *s;
    /* Size last: the list must not grow before At and the setter know the
     * extra row. Without it the other two behave like stock. */
    if (!poke(s->set_slot, (void *)hook_set) ||
        !poke(at, (void *)hook_at) ||
        !poke(size, (void *)hook_size)) {
        poke(size, (void *)s->size);
        poke(at, (void *)s->at);
        poke(s->set_slot, (void *)s->set);
        NOTE(TG_ERROR, "not installed: mprotect failed");
        return 0;
    }
    NOTE(TG_INFO, "installed: ANALOG added to Select Aircraft");
    return 1;
}

/* The line must be exactly BUILD_LINE. */
static int build_ok(const char *prop)
{
    size_t len = strlen(BUILD_LINE);
    while (prop) {
        if (!strncmp(prop, BUILD_LINE, len) &&
            (prop[len] == 0 || prop[len] == '\n' || prop[len] == '\r'))
            return 1;
        prop = strchr(prop, '\n');
        if (prop) prop++;
    }
    return 0;
}

#ifdef TG_ANALOG_TEST
/* Host tests reach into the statics through this file being #included. */
void test_reset(void)
{
    memset(&g_ew, 0, sizeof g_ew);
    g_row = -1;
}
#else   /* the device side ---------------------------------------------------- */

#include <dlfcn.h>

static void resolve(void *h, ew_syms_t *s)
{
    memset(s, 0, sizeof *s);
#define SYM(field, name) (*(void **)(&s->field) = dlsym(h, name))
    SYM(ds_vmt, "__vmt_DuStatusMenuUavSwitchItemMenuDataSource");
    SYM(size, "DuStatusMenuUavSwitchItemMenuDataSource_Size");
    SYM(at, "DuStatusMenuUavSwitchItemMenuDataSource_At");
    SYM(set, "DuStatusMenuUavSwitchDataSource_OnSetToSetUavType");
    SYM(dismiss, "DuStatusMenuUavSwitchDataSource_DismissCurrentMenu");
    SYM(value_class, "__vmt_MxBindableMenuItemIndexedImageValue");
    SYM(new_str, "EwNewStringAnsi");
    SYM(share_str, "EwShareString");
    SYM(new_obj, "EwNewObjectIndirect");
    SYM(copy_tile, "MxBindableMenuItemData_CreateCopy");
    SYM(post, "EwPostSignal");
#undef SYM
    if (s->ds_vmt)
        s->set_slot = (void **)((char *)s->ds_vmt + SET_GOT_FROM_VMT);
}

/* The loader runs before dji_glasses has loaded libew_gls.so. */
static void *worker(void *arg)
{
    (void)arg;
    for (int i = 0; i < 160; i++) {   /* up to 40 s */
        void *h = dlopen("libew_gls.so", RTLD_NOW | RTLD_NOLOAD);
        if (!h) h = dlopen(TG_PATH_DJI_LIB_DIR "/libew_gls.so", RTLD_NOW | RTLD_NOLOAD);
        if (h) {
            ew_syms_t s;
            resolve(h, &s);
            install(&s);
            return NULL;
        }
        usleep(250 * 1000);
    }
    NOTE(TG_WARN, "not installed: libew_gls.so never loaded");
    return NULL;
}

__attribute__((visibility("default")))
int tg_mod_init(const tg_host *host)
{
    H = host;

    char buf[16384];
    int fd = open(TG_PATH_BUILD_PROP, O_RDONLY | O_CLOEXEC);
    ssize_t n = fd >= 0 ? read(fd, buf, sizeof buf - 1) : -1;
    if (fd >= 0) close(fd);
    buf[n > 0 ? n : 0] = 0;
    if (!build_ok(buf)) {
        /* The offsets above are for this one build; on anything else the
           pointer checks would fail anyway, but fail before patching. */
        TG_LOG(H, TG_WARN, "off: needs fw 01.00.1600 (build 38460)");
        return 0;
    }

    pthread_t th;
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    int r = pthread_create(&th, &a, worker, NULL);
    pthread_attr_destroy(&a);
    if (r != 0) TG_LOG(H, TG_ERROR, "off: no worker thread");
    return 0;   /* everything above only declined; the start stays healthy */
}
#endif

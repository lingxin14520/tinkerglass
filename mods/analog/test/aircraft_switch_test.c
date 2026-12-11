// SPDX-License-Identifier: AGPL-3.0-or-later
#include <assert.h>
#include <stdlib.h>
#include <sys/wait.h>
#define TG_ANALOG_TEST 1
#include "../aircraft_switch.c"
#include "../files_lock.h"

static char tile[152] __attribute__((aligned(8)));
static char copy[152] __attribute__((aligned(8)));
static char value[8], kind[8], text[32];
static int count = 3, selected = -1, posts, allocation_fails;
static int count_items(void *ds) { (void)ds; return count; }
static void *get_item(void *ds, int i) { (void)ds; assert(i >= 0 && i < count); return tile; }
static void select_item(void *self, int i) { (void)self; selected = i; }
static void dismiss(void) {}
static void *new_string(const char *s) {
    snprintf(text, sizeof text, "%s", s);
    return allocation_fails ? NULL : text;
}
static void *share_string(void *s) { return s; }
static void *new_object(const void *cls, long arg) { (void)cls; (void)arg; return value; }
static void *copy_item(void *p) { return memcpy(copy, p, sizeof copy); }
static void post(slot_t slot, void *sender) {
    assert(slot.obj == sender && slot.fn == (void *)dismiss);
    posts++;
}
int main(void) {
    assert(build_ok(BUILD_LINE "\n"));
    assert(build_ok("other=value\n" BUILD_LINE "\r\n"));
    assert(!build_ok(BUILD_LINE "0\n"));
    assert(!build_ok("x" BUILD_LINE "\n"));
    assert(!build_ok(""));
    size_t page_size = (size_t)sysconf(_SC_PAGESIZE);
    void **vmt = mmap(NULL, page_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    void **got = mmap(NULL, page_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(vmt != MAP_FAILED && got != MAP_FAILED);
    vmt[SLOT_SIZE] = (void *)count_items;
    vmt[SLOT_AT] = (void *)get_item;
    got[0] = (void *)select_item;
    *(int32_t *)(tile + TILE_TYPE) = TILE_TYPE_UAV_SWITCH;
    assert(!mprotect(vmt, page_size, PROT_READ));
    assert(!mprotect(got, page_size, PROT_READ));
    ew_syms_t syms = {
        .ds_vmt=vmt, .set_slot=got, .size=count_items, .at=get_item, .set=select_item,
        .dismiss=(void *)dismiss, .value_class=kind, .new_str=new_string,
        .share_str=share_string, .new_obj=new_object, .copy_tile=copy_item, .post=post,
    };
    ew_syms_t missing = syms;
    missing.post = NULL;
    assert(!install(&missing));
    missing = syms;
    missing.set = NULL;
    assert(!install(&missing));
    missing = syms;
    missing.set_slot = &got[1];
    assert(!install(&missing));
    assert(install(&syms));
    int (*size)(void *) = (void *)vmt[SLOT_SIZE];
    void *(*at)(void *,int) = (void *)vmt[SLOT_AT];
    void (*press)(void *,int) = (void *)got[0];
    assert(size(NULL) == count + 1);
    assert(at(NULL, 1) == tile);
    void *added = at(NULL, count);
    assert(added == copy);
    assert(strcmp(*(char **)((char *)added + TILE_TITLE), "ANALOG") == 0);
    assert(size(NULL) == count + 1 && g_row == count);
    char root[] = "/tmp/tg-analog-entry-XXXXXX";
    assert(mkdtemp(root));
    snprintf(g_launch, sizeof g_launch, "%s/launch-", root);
    press(NULL, 1);
    assert(selected == 1 && posts == 0);
    press(NULL, count);
    assert(posts == 1 && selected == 1);
    char paths[TG_REQUEST_MAX][TG_REQUEST_PATH], content[128];
    assert(tg_request_list(g_launch, paths, TG_REQUEST_MAX) == 1);
    assert(tg_request_take(paths[0], content, sizeof content) == 7);
    assert(!strcmp(content, "analog\n"));
    snprintf(g_launch, sizeof g_launch, "%s/missing/launch-", root);
    press(NULL, count);
    assert(posts == 1);
    allocation_fails = 1;
    assert(!at(NULL, count) && g_row == -1);
    allocation_fails = 0;
    count = 0;
    assert(size(NULL) == 0 && g_row == -1);

    assert(!receiver_running(root));
    char lock_path[512];
    snprintf(lock_path, sizeof lock_path, "%s/service.lock", root);
    int fd = open(lock_path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    assert(fd >= 0 && !receiver_running(root));
    assert(!flock(fd, LOCK_EX | LOCK_NB));
    assert(receiver_running(root));
    close(fd);
    assert(!receiver_running(root));
    unlink(lock_path);
    rmdir(root);
    munmap(vmt, page_size);
    munmap(got, page_size);
    puts("ANALOG menu, launch queue, firmware guards and receiver lock passed");
    return 0;
}

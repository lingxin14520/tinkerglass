/* Exercise real popup publication and capture without a device. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../capture_card.h"

static void publish(int fd, const void *data, size_t n) {
    assert(pwrite(fd, data, n, 0) == (ssize_t)n);
}

static unsigned waited;
static int fd_to_finish = -1;
static tg_popup_hdr *publishing;
static void repaint(unsigned ms) {
    waited += ms;
    if (fd_to_finish >= 0 && waited >= 25) {
        publishing->seq++;
        publish(fd_to_finish, publishing, sizeof *publishing);
        fd_to_finish = -1;
    }
}

int main(void) {
    enum { W = 8, H = 6, N = 8 };
    FILE *f = tmpfile();
    assert(f);
    int fd = fileno(f);
    uint32_t canvas[W*H] = {0}, frame[W*H], copy[N], saved[W*H];
    for (int i = 0; i < W*H; i++) frame[i] = 0xff202020;
    canvas[W+1] = 0xffff8000;
    canvas[W+2] = 0x80008000;
    canvas[2*W+4] = 0xffffffff;
    size_t n = sizeof(tg_popup_hdr) + sizeof copy;
    tg_popup_hdr *h = calloc(1, n);
    assert(h);
    *h = (tg_popup_hdr){.magic=TG_POPUP_MAGIC, .x=1, .y=1, .w=4, .h=2};
    capture_card c = {1, 1, 4, 2, copy};
    publish(fd, h, n);
    assert(!capture_read(fd, c, W, H));
    assert(tg_popup_write(h, canvas, W));
    publish(fd, h, n);
    assert(capture_read(fd, c, W, H));
    assert(!capture_present(frame, W, c));
    capture_compose(frame, W, c, 0);
    assert(frame[0] == 0xff202020 && frame[W+1] == canvas[W+1]);
    assert(frame[W+2] == 0xff105010 && frame[2*W+4] == 0xffffffff);
    assert(frame[W+3] == 0xff202020 && frame[W+5] == 0xff202020);
    assert(capture_present(frame, W, c));
    memcpy(saved, frame, sizeof saved);
    capture_compose(frame, W, c, 1);
    assert(!memcmp(saved, frame, sizeof saved));
    assert(!capture_read(fd, c, 4, H) && !capture_read(fd, c, W, 2));
    h->seq++;
    publish(fd, h, n);
    assert(!capture_read(fd, c, W, H));
    assert(!capture_stable(fd, c, W, H, repaint) && waited == 55);
    waited = 0;
    fd_to_finish = fd;
    publishing = h;
    assert(capture_stable(fd, c, W, H, repaint) && waited == 27);
    waited = 0;
    assert(capture_stable(fd, c, W, H, repaint) && waited == 0);
    h->x++;
    publish(fd, h, n);
    assert(!capture_read(fd, c, W, H));
    h->x--;
    publish(fd, h, n);
    assert(ftruncate(fd, (off_t)n-1) == 0);
    assert(!capture_read(fd, c, W, H));
    free(h);
    fclose(f);
    puts("popup capture OK");
}

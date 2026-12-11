#include <assert.h>
#include <stdio.h>
#include "../keyfilter.h"
#include "../touchfilter.h"
#include "../../../lib/ui/pointer.h"
static struct input_event event(int type, int code, int value) {
    return (struct input_event){ .type = type, .code = code, .value = value };
}
int main(void) {
    ui_pointer p = { .max_x = 3840, .max_y = 2160 };
    struct input_event e = event(EV_ABS, ABS_MT_TRACKING_ID, 3);
    assert(ui_pointer_feed(&p, &e) == 0);
    e = event(EV_ABS, ABS_MT_POSITION_X, 1920); assert(!ui_pointer_feed(&p, &e));
    e = event(EV_ABS, ABS_MT_POSITION_Y, 1080); assert(!ui_pointer_feed(&p, &e));
    e = event(EV_SYN, SYN_REPORT, 0); assert(ui_pointer_feed(&p, &e) == 2);
    assert(ui_axis(p.x, p.min_x, p.max_x, 1920) == 959);
    assert(ui_axis(p.y, p.min_y, p.max_y, 1080) == 539);
    assert(ui_axis(100, 0, 0, 1920) == -1);
    assert(ui_axis(-10, 0, 1920, 1920) == 0);
    assert(ui_axis(5000, 0, 1920, 1920) == 1919);
    assert(ui_pointer_feed(&p, &e) == 1); /* holding never confirms again */
    e = event(EV_ABS, ABS_MT_TRACKING_ID, -1); ui_pointer_feed(&p, &e);
    e = event(EV_SYN, SYN_REPORT, 0); assert(ui_pointer_feed(&p, &e) == 1);
    e = event(EV_SYN, SYN_DROPPED, 0); ui_pointer_feed(&p, &e);
    e = event(EV_ABS, ABS_MT_TRACKING_ID, 4); assert(!ui_pointer_feed(&p, &e));
    e = event(EV_SYN, SYN_REPORT, 0); assert(!ui_pointer_feed(&p, &e));
    assert(!p.have_x && !p.have_y);

    tf_state touch = {0};
    struct input_event ev[] = {
        event(EV_ABS, ABS_MT_TRACKING_ID, 2), event(EV_ABS, ABS_MT_POSITION_X, 900), event(EV_SYN, SYN_REPORT, 0)
    };
    assert(tf_filter(&touch, ev, 3, 1) == 2); /* hover survives, contact does not */
    assert(ev[0].code == ABS_MT_POSITION_X);
    ev[0] = event(EV_ABS, ABS_MT_TRACKING_ID, -1);
    assert(tf_filter(&touch, ev, 1, 0) == 0); /* closing click cannot reach stock */
    ev[0] = event(EV_ABS, ABS_MT_TRACKING_ID, 5);
    assert(tf_filter(&touch, ev, 1, 0) == 1); /* next real click works */
    ev[0] = event(EV_ABS, ABS_MT_POSITION_X, 600);
    assert(tf_filter(&touch, ev, 1, 1) == 0); /* no dragging behind modal */
    ev[0] = event(EV_ABS, ABS_MT_TRACKING_ID, -1);
    assert(tf_filter(&touch, ev, 1, 1) == 1); /* opening click must release */
    ev[0] = event(EV_ABS, ABS_MT_POSITION_X, 500);
    assert(tf_filter(&touch, ev, 1, 0) == 1); /* cursor resumes after closure */

    kf_state keys = {0};
    unsigned codes[] = { KEY_ENTER, KEY_SPACE, BTN_TOUCH };
    for (int i = 0; i < 3; i++) {
        ev[0] = event(EV_KEY, codes[i], 1);
        assert(kf_filter(&keys, ev, 1, codes, 3, codes, 3, 0, NULL) == 0);
        ev[0] = event(EV_KEY, codes[i], 2);
        assert(kf_filter(&keys, ev, 1, codes, 0, codes, 3, 0, NULL) == 0);
        ev[0] = event(EV_KEY, codes[i], 0);
        assert(kf_filter(&keys, ev, 1, codes, 0, codes, 3, 0, NULL) == 0);
        ev[0] = event(EV_KEY, codes[i], 1);
        assert(kf_filter(&keys, ev, 1, codes, 0, codes, 3, 0, NULL) == 1);
        ev[0] = event(EV_KEY, codes[i], 0);
        assert(kf_filter(&keys, ev, 1, codes, 3, codes, 3, 0, NULL) == 1);
    }
    puts("motion event frames and modal capture OK");
}

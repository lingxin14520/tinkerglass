/* RC Motion input is a frame: TRACKING_ID can precede the coordinates.
 * Keep hover independent of contact so closing a popup cannot latch a press.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef TG_UI_POINTER_H
#define TG_UI_POINTER_H
#include <linux/input.h>
#include <stdint.h>

typedef struct {
    int x, y, have_x, have_y, down, pending, slot, lost;
    int min_x, max_x, min_y, max_y;
} ui_pointer;

static inline int ui_axis(int value, int min, int max, int pixels) {
    if (max <= min) return -1;
    if (value < min) value = min;
    if (value > max) value = max;
    return (int)(((int64_t)value - min) * (pixels - 1) / ((int64_t)max - min));
}

/* 0: incomplete, 1: hover/release frame, 2: new contact frame. */
static inline int ui_pointer_feed(ui_pointer *p, const struct input_event *e) {
    if (e->type == EV_SYN && e->code == SYN_DROPPED) {
        p->lost = 1; p->pending = 0; p->have_x = p->have_y = 0;
        return 0;
    }
    if (p->lost) {
        if (e->type == EV_SYN && e->code == SYN_REPORT) p->lost = 0;
        return 0;
    }
    if (e->type == EV_ABS) {
        if (e->code == ABS_MT_SLOT) p->slot = e->value;
        if (p->slot != 0) return 0;
        if (e->code == ABS_MT_POSITION_X || e->code == ABS_X) { p->x = e->value; p->have_x = 1; }
        if (e->code == ABS_MT_POSITION_Y || e->code == ABS_Y) { p->y = e->value; p->have_y = 1; }
        if (e->code == ABS_MT_TRACKING_ID) {
            if (e->value >= 0 && !p->down) p->pending = 1;
            p->down = e->value >= 0;
            if (!p->down) p->pending = 0;
        }
    }
    if (e->type == EV_KEY && e->code == BTN_TOUCH) {
        if (e->value == 1 && !p->down) p->pending = 1;
        p->down = e->value != 0;
        if (!p->down) p->pending = 0;
    }
    if (e->type != EV_SYN || e->code != SYN_REPORT) return 0;
    int click = p->pending && p->have_x && p->have_y;
    p->pending = 0;
    return p->have_x && p->have_y ? (click ? 2 : 1) : 0;
}
#endif

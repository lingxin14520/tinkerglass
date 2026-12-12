/* RC Motion input is a frame: TRACKING_ID can precede the coordinates.
 * Keep hover independent of contact so closing a popup cannot latch a press.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef TG_UI_POINTER_H
#define TG_UI_POINTER_H
#include <linux/input.h>
#include <stdint.h>
#include "tg_ui.h"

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

/* A stationary pointer stays clickable. Wheel/key navigation owns confirmation
 * until the pointer actually moves or a new touch arrives. */
typedef struct {
    int x, y, valid, focus;
    int64_t confirm_due, repeat_until;
} ui_motion;

static inline int ui_motion_visible(const ui_motion *m) { return m->valid && !m->focus; }

/* Both transitions request a redraw, even inside the normal cursor frame interval. */
static inline int ui_motion_navigate(ui_motion *m) {
    int redraw = ui_motion_visible(m);
    m->focus = 1;
    m->confirm_due = 0;
    return redraw;
}

static inline int ui_motion_position(ui_motion *m, int x, int y, int contact) {
    int was = ui_motion_visible(m);
    if (contact || (m->valid && (x != m->x || y != m->y))) m->focus = 0;
    m->x = x; m->y = y; m->valid = 1;
    return !was && ui_motion_visible(m);
}

/* Some triggers emit both Enter and a touch. Give the touch first chance. */
static inline void ui_motion_enter(ui_motion *m, int64_t now) {
    if (!m->confirm_due && now >= m->repeat_until) m->confirm_due = now + 60;
}

static inline int ui_motion_confirm(ui_motion *m, int64_t now) {
    m->confirm_due = 0;
    if (now < m->repeat_until) return TG_UI_NONE;
    m->repeat_until = now + 250;
    return ui_motion_visible(m) ? TG_UI_POINTER : TG_UI_OK;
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

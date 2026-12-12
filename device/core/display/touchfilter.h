/* Keep stock hover coordinates flowing, but never give it a contact that began
 * behind a popup. State survives popup closure until the real release arrives.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef TG_TOUCHFILTER_H
#define TG_TOUCHFILTER_H
#include <linux/input.h>
#include <stddef.h>
typedef struct { int slot, taken_id[32]; unsigned char down[32], taken[32]; } tf_state;
static inline size_t tf_filter(tf_state *s, struct input_event *ev, size_t n, int blocked) {
    size_t out = 0;
    for (size_t i = 0; i < n; i++) {
        struct input_event e = ev[i];
        int keep = 1;
        if (e.type == EV_ABS && e.code == ABS_MT_SLOT) s->slot = e.value;
        int slot = s->slot;
        if (e.type == EV_ABS && e.code == ABS_MT_TRACKING_ID) {
            if (slot < 0 || slot >= 32) keep = !blocked;
            else if (e.value < 0) {
                keep = s->down[slot];
                s->down[slot] = s->taken[slot] = 0;
            } else if (blocked || (s->taken[slot] && s->taken_id[slot] == e.value)) {
                /* A repeated ID belongs to the popup. A different ID after a lost release is a new contact. */
                keep = 0; s->taken[slot] = 1; s->taken_id[slot] = e.value;
            } else {
                s->taken[slot] = 0;
                s->down[slot] = 1;
            }
        } else if (e.type == EV_ABS && slot >= 0 && slot < 32 && s->down[slot] && blocked &&
                   (e.code == ABS_MT_POSITION_X || e.code == ABS_MT_POSITION_Y || e.code == ABS_X || e.code == ABS_Y)) {
            keep = 0; /* no dragging a stock control while our popup has focus */
        } else if (e.type == EV_REL && blocked) keep = 0;
        if (keep) ev[out++] = e;
    }
    return out;
}
#endif

/* tg_ui internals shared by ui.c and draw.c. SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef TG_UI_INTERNAL_H
#define TG_UI_INTERNAL_H

#include "tg_popup.h"
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#include "tg_ui.h"
#include "pointer.h"

typedef struct {
    uint8_t *blob;
    size_t size;
    int line_h, count;
    const uint8_t *table, *data;
} ui_font;

#define UI_FRAMES 3

/* popup mode: the card the UI shows over itself (core.display), most of the screen */
#define POP_X 340
#define POP_Y 70
#define POP_W 1240
#define POP_H 940

struct tg_ui {
    char app[32];
    uint32_t *px;                    /* canvas */
    ui_font font[TG_FONT_COUNT];
    /* buttons + RC Motion 3 (ext_touch / wheel_keys / ext_key) */
    int key_fd[2];
    int extra_fd[3];                 /* 0: ext_touch, 1: wheel_keys, 2: ext_key */
    ui_pointer pointer;
    int cursor_x, cursor_y, cursor_valid, click_x, click_y;
    int64_t opened_ms, back_down_ms, confirm_due, last_confirm, cursor_ms, cursor_present_ms;
    struct { int area, index, x, y, w, h; } targets[96];
    int ntargets;
    /* GUI-hide lease */
    int lease_fd;
    /* popup mode: shared frame file and its lock (core.display shows it) */
    int popup, popup_fd, popup_lock;
    int pop_x, pop_y, pop_w, pop_h;
    tg_popup_hdr *popup_map;
    size_t popup_len;
    /* display */
    void *ion, *dev, *disp;
    int8_t plane;
    void *desc[UI_FRAMES];
    uint8_t *va[UI_FRAMES];
    int busy[UI_FRAMES];
    uint8_t *nv12;                   /* staging (cached) before the copy to the frame */
    pthread_mutex_t mu;
    uint32_t pushed;
    int dump_n;                      /* host builds */
    int row_box[4];                  /* the selected row of the last tg_ui_pane */
    int row_box_ok;
};

void ui_log(tg_ui *ui, char level, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int ui_fonts_load(tg_ui *ui, const char *dir);
void ui_fonts_free(tg_ui *ui);

#endif

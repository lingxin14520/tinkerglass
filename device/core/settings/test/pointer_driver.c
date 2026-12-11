#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../../lib/ui/ui_internal.h"
int main(int argc, char **argv) {
    assert(argc == 2);
    tg_ui ui = { .popup = 1, .pop_x = POP_X, .pop_y = POP_Y, .pop_w = POP_W, .pop_h = POP_H };
    ui.px = calloc((size_t)TG_UI_W * TG_UI_H, 4);
    assert(ui.px && ui_fonts_load(&ui, argv[1]) == 0);
    tg_ui_tab tabs[] = {{ .label = "First" }, { .label = "Second" }};
    tg_ui_item items[24];
    for (int i = 0; i < 24; i++) items[i] = (tg_ui_item){ .kind = TG_ITEM_ACTION, .label = "Action" };
    items[0].kind = TG_ITEM_HEADER;
    tg_ui_screen s = { .tabs = tabs, .ntabs = 2, .focus = 1, .items = items, .n = 24, .sel = 1 };
    tg_ui_pane(&ui, &s);
    int area, index;
    ui.click_x = 400; ui.click_y = 210;
    assert(tg_ui_pointer_target(&ui, &area, &index) && area == 0 && index == 0);
    ui.click_x = 100; ui.click_y = 210; /* popup-relative coordinates must not hit */
    assert(!tg_ui_pointer_target(&ui, &area, &index));
    for (int i = 0; i < ui.ntargets; i++) {
        const typeof(ui.targets[0]) *t = &ui.targets[i];
        if (t->area == 1) assert(t->index > 0 && t->index < 10); /* no header, no off-screen controls */
    }
    s.sel = 23;
    tg_ui_pane(&ui, &s);
    int found = 0;
    for (int i = 0; i < ui.ntargets; i++) {
        const typeof(ui.targets[0]) *t = &ui.targets[i];
        if (t->area == 1 && t->index == 23) {
            ui.click_x = t->x + t->w / 2; ui.click_y = t->y + t->h / 2;
            assert(tg_ui_pointer_target(&ui, &area, &index) && index == 23);
            found = 1;
        }
    }
    assert(found);
    /* Modal clears the pane targets; clicking the old row cannot activate it. */
    tg_ui_targets_clear(&ui);
    tg_ui_target_rect(&ui, 2, 0, 700, 650, 200, 80);
    ui.click_x = 400; ui.click_y = 210;
    assert(!tg_ui_pointer_target(&ui, &area, &index));
    ui.click_x = 750; ui.click_y = 680;
    assert(tg_ui_pointer_target(&ui, &area, &index) && area == 2 && index == 0);
    ui_fonts_free(&ui); free(ui.px);
    puts("popup origin, scrolling, noninteractive rows and modal targets OK");
}

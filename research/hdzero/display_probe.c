/* Exercise Tinkerglass' host display backend with the decoded bench frame. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "tg_ui.h"

enum { width = 960, height = 720, display_width = 1440 };

static void draw_frame(uint32_t *canvas, const uint8_t *frame) {
    const int margin = (TG_UI_W - display_width) / 2;
    for (int y = 0; y < TG_UI_H; ++y) {
        const uint8_t *row = frame + 4 * width * (y * height / TG_UI_H);
        for (int x = 0; x < TG_UI_W; ++x) {
            uint32_t pixel = 0xff000000u;
            if (x >= margin && x < margin + display_width) {
                const uint8_t *rgb = row + 4 * ((x - margin) * width / display_width);
                pixel |= ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
            }
            canvas[y * TG_UI_W + x] = pixel;
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    FILE *file = fopen(argv[1], "rb");
    if (!file) return 1;
    const size_t bytes = (size_t)width * height * 4;
    uint8_t *frame = malloc(bytes);
    int ok = frame && fread(frame, 1, bytes, file) == bytes && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!ok) { free(frame); return 1; }
    tg_ui *ui = tg_ui_open("hdzero_bench");
    if (ui) {
        tg_ui_message(ui, "HDZero", "OK: test card");
        ok = tg_ui_present(ui) == 0 && tg_ui_key(ui, -1) == TG_UI_OK;
        if (ok) {
            draw_frame(tg_ui_pixels(ui), frame);
            ok = tg_ui_present(ui) == 0 && tg_ui_key(ui, -1) == TG_UI_BACK;
        }
        tg_ui_close(ui);
    } else {
        ok = 0;
    }
    free(frame);
    return ok ? 0 : 1;
}

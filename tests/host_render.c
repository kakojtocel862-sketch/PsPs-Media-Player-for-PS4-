/* Host-side preview: renders the UI to PPM files so it can be inspected without a PS4. */
#include "../src/app.h"
#include <stdio.h>
#include <stdlib.h>

static uint8_t *slurp(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(2); }
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*n + 1); fread(b, 1, *n, f); b[*n] = 0; fclose(f); return b;
}
static void dump(Fb *fb, const char *path) {
    FILE *f = fopen(path, "wb"); fprintf(f, "P6\n%d %d\n255\n", fb->w, fb->h);
    for (int y = 0; y < fb->h; y++) for (int x = 0; x < fb->w; x++) {
        uint32_t p = fb->px[y * fb->pitch + x]; fputc(p >> 16, f); fputc(p >> 8, f); fputc(p, f);
    }
    fclose(f);
}
int main(int argc, char **argv) {
    const char *pl = argc > 1 ? argv[1] : "tests/sample.m3u";
    size_t ns, nl, np;
    uint8_t *fs = slurp("assets/font_32.bin", &ns), *fl = slurp("assets/font_56.bin", &nl), *pt = slurp(pl, &np);
    App a; if (app_init(&a, fs, ns, fl, nl)) { puts("font load failed"); return 1; }
    if (app_set_playlist(&a, (char *)pt, np)) { puts("playlist failed"); return 1; }
    Fb fb = { calloc(1920 * 1080, 4), 1920, 1080, 1920 };
    app_draw(&a, &fb); dump(&fb, "/tmp/ui_list.ppm");
    app_button(&a, BTN_DOWN); app_button(&a, BTN_R1); app_draw(&a, &fb); dump(&fb, "/tmp/ui_group.ppm");
    app_button(&a, BTN_CROSS); app_draw(&a, &fb); dump(&fb, "/tmp/ui_play.ppm");
    app_button(&a, BTN_CIRCLE); if (a.playing != -1) { puts("CIRCLE did not stop playback"); return 1; }
    app_free(&a); free(fb.px); free(fs); free(fl); free(pt); puts("rendered");
    return 0;
}

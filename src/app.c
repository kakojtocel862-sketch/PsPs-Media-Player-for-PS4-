#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 1920
#define H 1080
#define HEADER_H 130
#define FOOTER_H 90
#define ROW_H 60
#define LEFT_X 60
#define LEFT_W 480
#define RIGHT_X 580
#define RIGHT_W 1280

#define C_BG      RGB(14, 14, 28)
#define C_PANEL   RGB(24, 22, 48)
#define C_ACCENT  RGB(92, 110, 255)
#define C_TEXT    RGB(240, 242, 255)
#define C_DIM     RGB(150, 154, 190)
#define C_SELROW  RGB(44, 42, 92)

static const char *ALL = "Все каналы";

static int rows_visible(void) { return (H - HEADER_H - FOOTER_H - 20) / ROW_H; }

int app_init(App *a, const uint8_t *fs, size_t ns, const uint8_t *fl, size_t nl) {
    memset(a, 0, sizeof *a);
    a->playing = -1;
    a->font_s = font_load(fs, ns);
    a->font_l = font_load(fl, nl);
    return (a->font_s && a->font_l) ? 0 : -1;
}

static void rebuild_view(App *a) {
    free(a->view); a->view = NULL; a->nview = 0;
    a->view = (int *)malloc((a->list.count + 1) * sizeof(int));
    if (!a->view) return;
    const char *g = a->group == 0 ? NULL : a->groups[a->group - 1];
    for (size_t i = 0; i < a->list.count; i++) {
        const char *cg = a->list.items[i].group[0] ? a->list.items[i].group : "Без группы";
        if (!g || strcmp(cg, g) == 0) a->view[a->nview++] = (int)i;
    }
    a->sel = 0; a->scroll = 0;
}

int app_set_playlist(App *a, const char *text, size_t len) {
    m3u_free(&a->list);
    if (a->groups) { m3u_groups_free(a->groups, a->ngroups); a->groups = NULL; a->ngroups = 0; }
    free(a->view); a->view = NULL; a->nview = 0;
    a->group = 0; a->sel = 0; a->scroll = 0; a->playing = -1; a->status = NULL;
    if (m3u_parse(text, len, &a->list) != 0) return -1;
    if (m3u_groups(&a->list, &a->groups, &a->ngroups) != 0) { m3u_free(&a->list); return -1; }
    rebuild_view(a);
    a->status = a->list.count ? NULL : "Плейлист пуст или не содержит каналов";
    return 0;
}

void app_button(App *a, Btn b) {
    int ng = (int)a->ngroups + 1;
    if (a->playing >= 0) { if (b == BTN_CIRCLE) a->playing = -1; return; }
    switch (b) {
    case BTN_UP:    if (a->sel > 0) a->sel--; break;
    case BTN_DOWN:  if (a->sel + 1 < a->nview) a->sel++; break;
    case BTN_L1: case BTN_LEFT:   a->group = (a->group + ng - 1) % ng; rebuild_view(a); break;
    case BTN_R1: case BTN_RIGHT:  a->group = (a->group + 1) % ng; rebuild_view(a); break;
    case BTN_CROSS: if (a->nview) a->playing = a->view[a->sel]; break;
    default: break;
    }
    int rv = rows_visible();
    if (a->sel < a->scroll) a->scroll = a->sel;
    if (a->sel >= a->scroll + rv) a->scroll = a->sel - rv + 1;
}

static void draw_hint(Fb *fb, App *a, int *x, int y, const char *key, const char *label) {
    int kw = text_width(a->font_s, key, -1);
    gfx_rrect(fb, *x, y - 4, kw + 28, 44, 10, C_PANEL);
    text_draw(fb, a->font_s, *x + 14, y, key, C_ACCENT, 0);
    *x += kw + 28 + 14;
    *x += text_draw(fb, a->font_s, *x, y, label, C_DIM, 0) + 44;
}

void app_draw(App *a, Fb *fb) {
    char buf[256];
    gfx_clear(fb, C_BG);

    /* header */
    text_draw(fb, a->font_l, LEFT_X, 30, "PsPs Player", C_TEXT, 0);
    snprintf(buf, sizeof buf, "%d из %zu каналов", a->nview, a->list.count);
    int bw = text_width(a->font_s, buf, -1);
    text_draw(fb, a->font_s, W - LEFT_X - bw, 62, buf, C_DIM, 0);
    gfx_rect(fb, LEFT_X, HEADER_H - 8, W - 2 * LEFT_X, 3, C_PANEL);

    /* groups */
    int top = HEADER_H + 10;
    gfx_rrect(fb, LEFT_X, top, LEFT_W, H - top - FOOTER_H, 18, C_PANEL);
    int ng = (int)a->ngroups + 1, gv = (H - top - FOOTER_H - 30) / ROW_H;
    int gfirst = a->group >= gv ? a->group - gv + 1 : 0;
    for (int i = gfirst; i < ng && i < gfirst + gv; i++) {
        int y = top + 15 + (i - gfirst) * ROW_H;
        const char *name = i == 0 ? ALL : a->groups[i - 1];
        if (i == a->group) gfx_rrect(fb, LEFT_X + 12, y, LEFT_W - 24, ROW_H - 6, 12, C_ACCENT);
        text_draw(fb, a->font_s, LEFT_X + 30, y + 7, name, i == a->group ? C_TEXT : C_DIM, LEFT_W - 60);
    }

    /* channels */
    int rv = rows_visible();
    for (int r = 0; r < rv && a->scroll + r < a->nview; r++) {
        int idx = a->scroll + r, y = top + r * ROW_H;
        const M3uChannel *c = &a->list.items[a->view[idx]];
        int sel = idx == a->sel;
        if (sel) { gfx_rrect(fb, RIGHT_X, y, RIGHT_W, ROW_H - 6, 12, C_SELROW); gfx_rect(fb, RIGHT_X, y + 8, 6, ROW_H - 22, C_ACCENT); }
        snprintf(buf, sizeof buf, "%d", idx + 1);
        text_draw(fb, a->font_s, RIGHT_X + 24, y + 7, buf, C_DIM, 90);
        text_draw(fb, a->font_s, RIGHT_X + 120, y + 7, c->name, sel ? C_TEXT : RGB(205, 208, 235), RIGHT_W - 140);
    }
    if (a->nview > rv) {   /* scrollbar */
        int bh = (H - top - FOOTER_H) , th = bh * rv / a->nview; if (th < 40) th = 40;
        int ty = top + (bh - th) * a->scroll / (a->nview - rv > 0 ? a->nview - rv : 1);
        gfx_rrect(fb, W - 44, ty, 8, th, 4, C_ACCENT);
    }
    if (a->status) text_draw(fb, a->font_s, RIGHT_X + 24, top + 20, a->status, C_DIM, RIGHT_W - 40);

    /* footer hints */
    int x = LEFT_X, y = H - FOOTER_H + 22;
    draw_hint(fb, a, &x, y, "✕", "Смотреть");
    draw_hint(fb, a, &x, y, "L1 / R1", "Группа");
    draw_hint(fb, a, &x, y, "↑ ↓", "Выбор");
    draw_hint(fb, a, &x, y, "○", "Назад");

    /* playback placeholder (step 2: SceAvPlayer) */
    if (a->playing >= 0) {
        const M3uChannel *c = &a->list.items[a->playing];
        gfx_rrect(fb, 260, 380, W - 520, 320, 24, RGB(10, 10, 22));
        gfx_rrect(fb, 260, 380, W - 520, 6, 3, C_ACCENT);
        text_draw(fb, a->font_l, 320, 420, c->name, C_TEXT, W - 640);
        text_draw(fb, a->font_s, 320, 520, c->url, C_DIM, W - 640);
        text_draw(fb, a->font_s, 320, 620, "Воспроизведение будет подключено на следующем шаге", C_ACCENT, W - 640);
    }
}

void app_free(App *a) {
    m3u_free(&a->list);
    if (a->groups) m3u_groups_free(a->groups, a->ngroups);
    free(a->view);
    font_free(a->font_s); font_free(a->font_l);
    memset(a, 0, sizeof *a);
}

/*
 * PS4 platform layer (OpenOrbis PS4 Toolchain): video out, DualShock 4, file loading.
 *
 * NOT compiled or run by the author: written from the toolchain samples' API as remembered.
 * Header/constant names occasionally differ between toolchain releases - if the compiler
 * complains, compare with samples/graphics and samples/pad in your OpenOrbis checkout.
 * All platform-specific code lives in this one file; the UI (app.c) is tested on a PC.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>

#include "app.h"

#define W 1920
#define H 1080
#define NBUF 2
/* В OpenOrbis v0.5.4 этих имён нет — значения из примеров тулчейна (samples/_common/graphics.cpp). */
#define PSPS_VO_BUS_MAIN        0
#define PSPS_VO_FMT_BGRA_SRGB   0x80000000 /* A8R8G8B8_SRGB, как в graphics sample */

#define ALIGN2M(x) (((x) + 0x1FFFFF) & ~(size_t)0x1FFFFF)

#define ASSET_DIR     "/app0/assets/"
#define PLAYLIST_PATHS { "/data/psps/playlist.m3u", "/data/psps/playlist.m3u8", ASSET_DIR "sample.m3u" }

static uint8_t *read_file(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return NULL; }
    uint8_t *b = (uint8_t *)malloc((size_t)sz + 1);
    if (!b) { fclose(f); return NULL; }
    *n = fread(b, 1, (size_t)sz, f); b[*n] = 0; fclose(f);
    return b;
}

/* ---- video out -------------------------------------------------------- */
static int32_t video;
static void *fb_mem[NBUF];
static int cur;
static OrbisKernelEqueue flip_q;

static int video_init(void) {
    video = sceVideoOutOpen(ORBIS_USER_SERVICE_USER_ID_SYSTEM, PSPS_VO_BUS_MAIN, 0, NULL);
    if (video < 0) return -1;

    size_t one = ALIGN2M((size_t)W * H * 4), total = one * NBUF;
    off_t phys = 0; void *base = NULL;
    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), total, 0x200000, 3, &phys) < 0) return -2;
    if (sceKernelMapDirectMemory(&base, total, ORBIS_KERNEL_PROT_CPU_READ | ORBIS_KERNEL_PROT_CPU_WRITE | ORBIS_KERNEL_PROT_GPU_ALL, 0, phys, 0x200000) < 0) return -3;
    for (int i = 0; i < NBUF; i++) fb_mem[i] = (uint8_t *)base + one * i;

    OrbisVideoOutBufferAttribute attr;
    sceVideoOutSetBufferAttribute(&attr, PSPS_VO_FMT_BGRA_SRGB,
                                  ORBIS_VIDEO_OUT_TILING_MODE_LINEAR, ORBIS_VIDEO_OUT_ASPECT_RATIO_16_9, W, H, W);
    if (sceVideoOutRegisterBuffers(video, 0, fb_mem, NBUF, &attr) < 0) return -4;
    sceVideoOutSetFlipRate(video, 0);
    sceKernelCreateEqueue(&flip_q, "psps_flip");
    sceVideoOutAddFlipEvent(flip_q, video, NULL);
    return 0;
}

static void present(void) {
    sceVideoOutSubmitFlip(video, cur, ORBIS_VIDEO_OUT_FLIP_VSYNC, 0);
    OrbisKernelEvent ev; int cnt = 0;
    sceKernelWaitEqueue(flip_q, &ev, 1, &cnt, NULL);   /* ~60 fps pacing */
    cur = (cur + 1) % NBUF;
}

/* ---- pad -------------------------------------------------------------- */
static int32_t pad;

static int pad_init(void) {
    int32_t user = 0;
    OrbisUserServiceInitializeParams up;
    up.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    scePadInit();
    sceUserServiceInitialize(&up);
    sceUserServiceGetInitialUser(&user);
    pad = scePadOpen(user, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    return pad < 0 ? -1 : 0;
}

/* Edge-triggered with key repeat on D-pad up/down. */
static void poll_pad(App *a) {
    static uint32_t prev; static int hold_frames;
    OrbisPadData d;
    if (pad < 0 || scePadReadState(pad, &d) != 0) return;
    uint32_t now = d.buttons, edge = now & ~prev;
    struct { uint32_t mask; Btn b; } map[] = {
        { ORBIS_PAD_BUTTON_UP, BTN_UP }, { ORBIS_PAD_BUTTON_DOWN, BTN_DOWN },
        { ORBIS_PAD_BUTTON_LEFT, BTN_LEFT }, { ORBIS_PAD_BUTTON_RIGHT, BTN_RIGHT },
        { ORBIS_PAD_BUTTON_CROSS, BTN_CROSS }, { ORBIS_PAD_BUTTON_CIRCLE, BTN_CIRCLE },
        { ORBIS_PAD_BUTTON_L1, BTN_L1 }, { ORBIS_PAD_BUTTON_R1, BTN_R1 },
        { ORBIS_PAD_BUTTON_OPTIONS, BTN_OPTIONS },
    };
    for (unsigned i = 0; i < sizeof map / sizeof *map; i++) if (edge & map[i].mask) app_button(a, map[i].b);

    uint32_t vert = now & (ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN);
    hold_frames = vert ? hold_frames + 1 : 0;
    if (vert && hold_frames > 24 && hold_frames % 4 == 0) app_button(a, (vert & ORBIS_PAD_BUTTON_UP) ? BTN_UP : BTN_DOWN);
    prev = now;
}

/* ---- main ------------------------------------------------------------- */
int main(void) {
    if (video_init() != 0) return 1;
    pad_init();   /* the app still draws without a pad */

    Fb fb = { (uint32_t *)fb_mem[0], W, H, W };

    /* splash */
    size_t n = 0;
    uint8_t *splash = read_file(ASSET_DIR "splash.raw", &n);
    for (int i = 0; i < 150; i++) {
        fb.px = (uint32_t *)fb_mem[cur];
        if (splash && n >= (size_t)W * H * 4) gfx_blit_raw(&fb, (const uint32_t *)splash, W, H);
        else gfx_clear(&fb, RGB(14, 14, 28));
        present();
    }
    free(splash);

    /* app */
    size_t ns, nl;
    uint8_t *fs = read_file(ASSET_DIR "font_32.bin", &ns), *fl = read_file(ASSET_DIR "font_56.bin", &nl);
    App app;
    if (!fs || !fl || app_init(&app, fs, ns, fl, nl) != 0) return 2;   /* fonts are required */

    const char *paths[] = PLAYLIST_PATHS;
    int loaded = 0;
    for (unsigned i = 0; i < sizeof paths / sizeof *paths && !loaded; i++) {
        size_t pn; uint8_t *p = read_file(paths[i], &pn);
        if (!p) continue;
        loaded = app_set_playlist(&app, (const char *)p, pn) == 0;
        free(p);
    }
    if (!loaded || app.list.count == 0)
        app.status = "Положите плейлист в /data/psps/playlist.m3u (на USB: psps/playlist.m3u)";

    for (;;) {
        poll_pad(&app);
        fb.px = (uint32_t *)fb_mem[cur];
        app_draw(&app, &fb);
        present();
    }
    return 0;
}

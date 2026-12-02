#ifndef APP_H
#define APP_H
#include "gfx.h"
#include "m3u.h"

typedef enum { BTN_UP = 1, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_CROSS, BTN_CIRCLE, BTN_L1, BTN_R1, BTN_OPTIONS } Btn;

typedef struct {
    Font *font_s, *font_l;      /* 32 px list font, 56 px title font */
    M3uList list;
    char **groups; size_t ngroups;   /* index 0 is the virtual "Все каналы" group */
    int group;                       /* selected group (0 = all) */
    int *view; int nview;            /* channel indexes in the current group */
    int sel, scroll;                 /* selection / first visible row inside view */
    const char *status;              /* one-line message at the bottom, may be NULL */
    int playing;                     /* >=0 channel index being "played", -1 none */
} App;

int  app_init(App *a, const uint8_t *font_s, size_t ns, const uint8_t *font_l, size_t nl);
int  app_set_playlist(App *a, const char *text, size_t len);   /* 0 ok */
void app_button(App *a, Btn b);
void app_draw(App *a, Fb *fb);
void app_free(App *a);

#endif

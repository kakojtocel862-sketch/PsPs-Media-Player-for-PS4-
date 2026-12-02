#ifndef M3U_H
#define M3U_H
#include <stddef.h>

typedef struct {
    char *name;    /* display name (after the comma in #EXTINF) */
    char *url;     /* stream URL */
    char *group;   /* group-title or #EXTGRP, never NULL ("" if absent) */
    char *logo;    /* tvg-logo, never NULL */
    char *tvg_id;  /* tvg-id, never NULL */
} M3uChannel;

typedef struct {
    M3uChannel *items;
    size_t count, cap;
    /* 1 if the file is a plain HLS media/master playlist (one stream),
       not a channel list. Then items[0] is the playlist itself. */
    int is_hls_stream;
} M3uList;

/* Parse playlist text. Returns 0 on success, -1 on OOM / bad args. */
int  m3u_parse(const char *text, size_t len, M3uList *out);
void m3u_free(M3uList *l);

/* Unique group names in order of appearance. Caller frees with m3u_groups_free. */
int  m3u_groups(const M3uList *l, char ***groups, size_t *n);
void m3u_groups_free(char **groups, size_t n);

#endif

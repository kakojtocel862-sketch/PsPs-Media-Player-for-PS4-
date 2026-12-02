#include "m3u.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static char *dup_range(const char *s, size_t n) {
    char *p = (char *)malloc(n + 1);
    if (!p) return NULL;
    memcpy(p, s, n);
    p[n] = 0;
    return p;
}

static void trim_range(const char **s, size_t *n) {
    while (*n && (**s == ' ' || **s == '\t')) { (*s)++; (*n)--; }
    while (*n && ((*s)[*n - 1] == ' ' || (*s)[*n - 1] == '\t')) (*n)--;
}

static void free_channel(M3uChannel *c) {
    free(c->name); free(c->url); free(c->group); free(c->logo); free(c->tvg_id);
}

static int push(M3uList *l, M3uChannel *c) {
    if (l->count == l->cap) {
        size_t nc = l->cap ? l->cap * 2 : 64;
        M3uChannel *p = (M3uChannel *)realloc(l->items, nc * sizeof *p);
        if (!p) return -1;
        l->items = p; l->cap = nc;
    }
    l->items[l->count++] = *c;
    return 0;
}

/* Find attribute key="value" in [s, s+n). Case-insensitive key. Returns dup or "" */
static char *get_attr(const char *s, size_t n, const char *key) {
    size_t kl = strlen(key);
    for (size_t i = 0; i + kl + 2 <= n; i++) {
        int boundary = (i == 0) || s[i - 1] == ' ' || s[i - 1] == '\t';
        if (boundary && strncasecmp(s + i, key, kl) == 0 && s[i + kl] == '=' && s[i + kl + 1] == '"') {
            size_t b = i + kl + 2, e = b;
            while (e < n && s[e] != '"') e++;
            return dup_range(s + b, e - b);
        }
    }
    return dup_range("", 0);
}

static int starts_with(const char *s, size_t n, const char *p) {
    size_t pl = strlen(p);
    return n >= pl && strncasecmp(s, p, pl) == 0;
}

int m3u_parse(const char *text, size_t len, M3uList *out) {
    if (!text || !out) return -1;
    memset(out, 0, sizeof *out);

    /* skip UTF-8 BOM */
    if (len >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) {
        text += 3; len -= 3;
    }

    int have_pending = 0;
    M3uChannel pend; memset(&pend, 0, sizeof pend);
    char *ext_group = NULL;
    int saw_hls_tag = 0;

    size_t pos = 0;
    while (pos < len) {
        size_t e = pos;
        while (e < len && text[e] != '\n' && text[e] != '\r') e++;
        const char *ln = text + pos;
        size_t n = e - pos;
        while (e < len && (text[e] == '\n' || text[e] == '\r')) e++;
        pos = e;

        trim_range(&ln, &n);
        if (!n) continue;

        if (ln[0] == '#') {
            if (starts_with(ln, n, "#EXTINF:")) {
                if (have_pending) { free_channel(&pend); }
                memset(&pend, 0, sizeof pend);
                const char *a = ln + 8; size_t an = n - 8;
                /* find the first comma outside quotes */
                size_t i = 0; int inq = 0; size_t comma = an;
                for (; i < an; i++) {
                    if (a[i] == '"') inq = !inq;
                    else if (a[i] == ',' && !inq) { comma = i; break; }
                }
                pend.group  = get_attr(a, comma, "group-title");
                pend.logo   = get_attr(a, comma, "tvg-logo");
                pend.tvg_id = get_attr(a, comma, "tvg-id");
                const char *nm = (comma < an) ? a + comma + 1 : a + an;
                size_t nl = (comma < an) ? an - comma - 1 : 0;
                trim_range(&nm, &nl);
                if (!nl) { /* fall back to tvg-name */
                    char *tn = get_attr(a, comma, "tvg-name");
                    pend.name = tn;
                } else {
                    pend.name = dup_range(nm, nl);
                }
                have_pending = 1;
            } else if (starts_with(ln, n, "#EXTGRP:")) {
                const char *g = ln + 8; size_t gl = n - 8;
                trim_range(&g, &gl);
                free(ext_group);
                ext_group = dup_range(g, gl);
            } else if (starts_with(ln, n, "#EXT-X-STREAM-INF") || starts_with(ln, n, "#EXT-X-TARGETDURATION") ||
                       starts_with(ln, n, "#EXT-X-MEDIA-SEQUENCE")) {
                saw_hls_tag = 1;
            }
            continue;
        }

        /* a URL line */
        if (saw_hls_tag && !have_pending) continue; /* HLS variant/segment lines: ignore */

        M3uChannel c; memset(&c, 0, sizeof c);
        if (have_pending) {
            c = pend; memset(&pend, 0, sizeof pend); have_pending = 0;
        } else {
            c.name = dup_range(ln, n); c.group = dup_range("", 0);
            c.logo = dup_range("", 0); c.tvg_id = dup_range("", 0);
        }
        c.url = dup_range(ln, n);
        if (c.group && !c.group[0] && ext_group && ext_group[0]) { free(c.group); c.group = strdup(ext_group); }
        free(ext_group); ext_group = NULL; /* #EXTGRP applies to the next entry only */
        if (!c.name || !c.url || !c.group || !c.logo || !c.tvg_id || push(out, &c) != 0) {
            free_channel(&c); free(ext_group); m3u_free(out); return -1;
        }
    }
    if (have_pending) free_channel(&pend);
    free(ext_group);

    if (saw_hls_tag && out->count == 0) {
        /* The file itself is an HLS playlist: expose it as one stream (URL filled by caller). */
        out->is_hls_stream = 1;
    }
    return 0;
}

void m3u_free(M3uList *l) {
    if (!l) return;
    for (size_t i = 0; i < l->count; i++) free_channel(&l->items[i]);
    free(l->items);
    memset(l, 0, sizeof *l);
}

int m3u_groups(const M3uList *l, char ***groups, size_t *n) {
    char **g = NULL; size_t cnt = 0, cap = 0;
    for (size_t i = 0; i < l->count; i++) {
        const char *name = l->items[i].group[0] ? l->items[i].group : "Без группы";
        size_t j = 0;
        for (; j < cnt; j++) if (strcmp(g[j], name) == 0) break;
        if (j < cnt) continue;
        if (cnt == cap) {
            size_t nc = cap ? cap * 2 : 16;
            char **p = (char **)realloc(g, nc * sizeof *p);
            if (!p) { m3u_groups_free(g, cnt); return -1; }
            g = p; cap = nc;
        }
        g[cnt] = strdup(name);
        if (!g[cnt]) { m3u_groups_free(g, cnt); return -1; }
        cnt++;
    }
    *groups = g; *n = cnt;
    return 0;
}

void m3u_groups_free(char **g, size_t n) {
    for (size_t i = 0; i < n; i++) free(g[i]);
    free(g);
}

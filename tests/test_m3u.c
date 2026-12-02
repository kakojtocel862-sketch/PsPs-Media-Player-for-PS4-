#include "../src/m3u.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static char *slurp(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(2); }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc(sz + 1); *n = fread(b, 1, sz, f); b[*n] = 0; fclose(f); return b;
}

int main(void) {
    size_t n; char *t = slurp("tests/sample.m3u", &n);
    M3uList l;
    CHECK(m3u_parse(t, n, &l) == 0);
    CHECK(l.count == 5);
    CHECK(!strcmp(l.items[0].name, "Первый канал, HD"));
    CHECK(!strcmp(l.items[0].group, "Новости"));
    CHECK(!strcmp(l.items[0].tvg_id, "first"));
    CHECK(!strcmp(l.items[0].logo, "http://x/1.png"));
    CHECK(!strcmp(l.items[0].url, "http://example.com/1/index.m3u8"));
    CHECK(!strcmp(l.items[1].name, "Fallback"));
    CHECK(!strcmp(l.items[2].name, "Матч ТВ"));
    CHECK(!strcmp(l.items[2].group, "Спорт"));
    CHECK(!strcmp(l.items[2].url, "rtmp://example.com/live/match"));
    CHECK(!strcmp(l.items[3].group, "Новости, мир"));
    CHECK(!strcmp(l.items[3].name, "Euronews"));
    CHECK(!strcmp(l.items[4].url, "http://example.com/bare_url.mp4"));
    char **g; size_t gn;
    CHECK(m3u_groups(&l, &g, &gn) == 0);
    CHECK(gn == 5); /* Новости, Кино, Спорт, "Новости, мир", Без группы */
    m3u_groups_free(g, gn);
    m3u_free(&l); free(t);

    t = slurp("tests/hls_master.m3u8", &n);
    CHECK(m3u_parse(t, n, &l) == 0);
    CHECK(l.count == 0 && l.is_hls_stream == 1);
    m3u_free(&l); free(t);

    CHECK(m3u_parse("", 0, &l) == 0 && l.count == 0);
    m3u_free(&l);
    const char *bom = "\xEF\xBB\xBF#EXTM3U\n#EXTINF:-1,A\nhttp://a\n";
    CHECK(m3u_parse(bom, strlen(bom), &l) == 0 && l.count == 1);
    m3u_free(&l);

    printf(fails ? "%d FAILED\n" : "all tests passed\n", fails);
    return fails != 0;
}

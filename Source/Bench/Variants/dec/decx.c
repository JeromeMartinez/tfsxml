/* decx.c : temps de tfsxml_decode_buffer sur les textes et attributs avec references, avec et sans place apres le resultat ; compile avec -DLIB=\"fichier.c\" */
#define _CRT_SECURE_NO_WARNINGS
#include LIB
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifndef PLAIN
#define PLAIN 0
#endif
#ifndef LMIN0
#define LMIN0 0
#define LMAX0 ~0u
#endif
static unsigned LMIN = LMIN0, LMAX = LMAX0;
#ifdef __EMSCRIPTEN__
#define ROUNDS 300
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e9 + t.tv_nsec; }
#else
#define ROUNDS 12
static double now(void) { struct timespec t; timespec_get(&t, TIME_UTC); return t.tv_sec * 1e9 + t.tv_nsec; }
#endif
static tfsxml_string* T; static unsigned NT, CT; static int cdata; static unsigned long bytes, refs;
static void add(const tfsxml_string* v) {
    unsigned i;
    if (PLAIN ? (v->flags & TFSXML_ENCODED) != 0 || !v->len || !v->buf : (v->flags & TFSXML_ENCODED) != TFSXML_REFERENCE) { cdata += (v->flags & TFSXML_ENCODED) != 0; return; }
    if (v->len < LMIN || v->len > LMAX) return;
    if (NT == CT) T = (tfsxml_string*)realloc(T, (CT = CT * 2 + 64) * sizeof *T);
    T[NT++] = *v; bytes += v->len; for (i = 0; i < v->len; i++) refs += v->buf[i] == '&';
}
static void level(tfsxml_parser* p) {
    tfsxml_string n, v, a, t; int children = 0; t.buf = 0; t.len = 0;
    for (;;) {
        if (!children && !tfsxml_text(p, &v)) t = v;
        if (tfsxml_next(p, &n)) break;
        if (tfsxml_type(&n) != TFSXML_ELEMENT) continue;
        children = 1;
        while (!tfsxml_attr(p, &a, &v)) add(&v);
        if (!tfsxml_enter(p)) level(p);
    }
    if (!children && t.len) add(&t);
}
int main(int c, char** a) {
    static char out[1 << 22]; int k, r, m; unsigned i; double best[2] = { 1e18, 1e18 }; unsigned* O; volatile unsigned sink = 0;
    if (getenv("LMIN")) LMIN = atoi(getenv("LMIN")); if (getenv("LMAX")) LMAX = atoi(getenv("LMAX"));
    for (k = 1; k < c; k++) { FILE* f = fopen(a[k], "rb"); char* s = (char*)calloc(1, 1 << 24); unsigned l = (unsigned)fread(s, 1, (1 << 24) - 64, f); tfsxml_parser p; fclose(f); if (tfsxml_init(&p, s, l, 0)) continue; tfsxml_finish(&p); level(&p); }
    if (!NT) return 1;
    if (getenv("N")) printf("%u textes, %lu octets, %lu references, %d avec CDATA\n", NT, bytes, refs, cdata);
    if (getenv("DUMP")) { for (i = 0; i < NT; i++) printf("%u\n", T[i].len); return 0; }
    O = (unsigned*)malloc(NT * sizeof *O); for (i = 0; i < NT; i++) O[i] = i;
    for (r = 0; r < ROUNDS; r++) {
        for (m = 0; m < 2; m++) { double t; for (i = NT - 1; i; i--) { unsigned j = (unsigned)rand() % (i + 1), t = O[i]; O[i] = O[j]; O[j] = t; } t = now(); unsigned s = 0; for (i = 0; i < NT; i++) { const tfsxml_string* v = &T[O[i]]; s += tfsxml_decode_buffer(out, v->len + (m ? 1 : 64), v); } t = now() - t; sink += s; if (t < best[m]) best[m] = t; }
    }
    printf("%.1f %.1f\n", best[0] / NT, best[1] / NT);
    return 0;
}

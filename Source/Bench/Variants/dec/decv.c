/* decv.c : temps de tfsjson_decode_buffer, avec et sans place apres le resultat ; compile avec -DLIB=\"fichier.c\" */
#define _CRT_SECURE_NO_WARNINGS
#include LIB
#include <stdio.h>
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
static tfsjson_string* T; static unsigned NT, CT;
static void add(const tfsjson_string* v) { if ((PLAIN ? (v->flags & TFSJSON_ENCODED) != 0 || !v->len || !v->buf : !(v->flags & TFSJSON_ENCODED)) || v->len < LMIN || v->len > LMAX) return; if (NT == CT) T = realloc(T, (CT = CT * 2 + 64) * sizeof *T); T[NT++] = *v; }
static void level(tfsjson_parser* p) {
    tfsjson_string n, v; tfsjson_enter(p);
    while (!tfsjson_next(p, &n)) { int t = tfsjson_type(&n); if (n.buf) add(&n); if (t == TFSJSON_OBJECT || t == TFSJSON_ARRAY) { level(p); continue; } if (!tfsjson_value(p, &v)) add(&v); }
}
int main(int c, char** a) {
    static char out[1 << 20]; int k, r, m; unsigned i; double best[2] = { 1e18, 1e18 }; unsigned* O; volatile unsigned sink = 0;
    if (getenv("LMIN")) LMIN = atoi(getenv("LMIN")); if (getenv("LMAX")) LMAX = atoi(getenv("LMAX"));
    for (k = 1; k < c; k++) { FILE* f = fopen(a[k], "rb"); char* s = calloc(1, 1 << 23); unsigned l = (unsigned)fread(s, 1, (1 << 23) - 64, f); tfsjson_parser p; tfsjson_string n; fclose(f); if (tfsjson_init(&p, s, l, 0)) continue; if (!tfsjson_next(&p, &n)) level(&p); }
    if (getenv("DUMP")) { for (i = 0; i < NT; i++) printf("%u\n", T[i].len); return 0; }
    O = malloc(NT * sizeof *O); for (i = 0; i < NT; i++) O[i] = i;
    for (r = 0; r < ROUNDS; r++) {
        for (m = 0; m < 2; m++) { double t; for (i = NT - 1; i; i--) { unsigned j = (unsigned)rand() % (i + 1), t = O[i]; O[i] = O[j]; O[j] = t; } t = now(); unsigned s = 0; for (i = 0; i < NT; i++) { const tfsjson_string* v = &T[O[i]]; s += tfsjson_decode_buffer(out, v->len + (m ? 1 : 64), v); } t = now() - t; sink += s; if (t < best[m]) best[m] = t; }
    }
    printf("%.1f %.1f\n", best[0] / NT, best[1] / NT);
    return 0;
}

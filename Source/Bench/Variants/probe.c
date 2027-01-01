/* Detection of AVX2, and speed of the search and of the decoding of a text of 1000 bytes */
#include "xml/v/F2.c"
#include <stdio.h>
#include <windows.h>
#include <intrin.h>
static double now(void) { LARGE_INTEGER c, f; QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f); return (double)c.QuadPart / (double)f.QuadPart; }
static char In[3 << 12], Out[3 << 12];
int main(void) {
    int info[4], k, a, o;
    __cpuidex(info, 0, 0);
    printf("REF leaf 0: %d", info[0]);
    __cpuidex(info, 1, 0);
    printf(", leaf 1 ecx: %08x, xgetbv: %x", info[2], (unsigned)_xgetbv(0));
    __cpuidex(info, 7, 0);
    printf(", leaf 7 ebx: %08x edx: %08x, AVX2 in tfsxml: %d, known: %d\n", info[1], info[3], tfsxml_has_avx2(), tfsxml_avx2_known);
    for (k = 0; k < 2; k++) {
        printf("REF %s:", k ? "decode" : "find");
        for (a = 0; a < 64; a += 16) {
            for (o = 0; o < (k ? 4096 : 1); o += 1040) {
                double best = 1e9;
                int r, i;
                unsigned sum = 0;
                char* const in = In + 4096 - ((size_t)In & 4095) + a;
                char* const out = Out + 4096 - ((size_t)Out & 4095) + o;
                memset(in, 'a', 1000);
                in[1000] = '<';
                in[1001] = '/';
                for (r = 0; r < 20; r++) {
                    const double t = now();
                    for (i = 0; i < 20000; i++) {
                        unsigned flags = 0;
                        sum += k ? tfsxml_decode_direct(out, in, 1000) : (unsigned)(tfsxml_find_content(in, in + 1002, '<', &flags) - in) + flags;
                    }
                    if (now() - t < best) {
                        best = now() - t;
                    }
                }
                printf(" %.1f%s", 1000 * 20000 / best / 1e9, sum ? "" : "!");
            }
        }
        printf(" GB/s\n");
    }
    return 0;
}

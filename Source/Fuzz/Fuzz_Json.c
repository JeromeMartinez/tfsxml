/* Copyright (c) MediaArea.net SARL

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

(MIT License)

*/

/*
 * Fuzz target of tfsjson (libFuzzer interface)
 *
 * For each input, with sanitizers catching memory and undefined behavior issues:
 * - all walk modes, with all data at once and with data in chunks (random
 *   sizes, byte per byte for small inputs): traces must be the same
 * - walk with random calls and random buffer refills
 * - string helpers compared to C library functions
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest/RegressionTest.h"
#include "tfsjson/tfsjson.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fail(const char* what, const trace* expected, const trace* got) {
    fprintf(stderr, "\n==== tfsjson fuzz check failed: %s\n", what);
    if (expected) {
        fprintf(stderr, "==== expected:\n%s\n", expected->buf ? expected->buf : "");
    }
    if (got) {
        fprintf(stderr, "==== got:\n%s\n", got->buf ? got->buf : "");
    }
    abort();
}

/* FNV-1a */
static unsigned hash(const unsigned char* data, size_t size) {
    unsigned long h = 2166136261UL;
    size_t i;
    for (i = 0; i < size; i++) {
        h ^= data[i];
        h = (h * 16777619UL) & 0xFFFFFFFFUL;
    }
    return (unsigned)h;
}

static void check_chunks(const unsigned char* data, size_t size, const walk_config* config, const trace* whole, const char* what) {
    trace chunked;
    trace_init(&chunked);
    if (json_walk(data, size, config, &chunked) || whole->len != chunked.len || memcmp(whole->buf, chunked.buf, whole->len)) {
        fail(what, whole, &chunked);
    }
    trace_free(&chunked);
}

static void check_walk(const unsigned char* data, size_t size, int mode, unsigned seed) {
    walk_config config;
    trace whole;
    memset(&config, 0, sizeof(config));
    config.mode = mode;
    config.seed = seed;
    trace_init(&whole);
    if (json_walk(data, size, &config, &whole)) {
        fail("walk with all data at once", NULL, &whole);
    }

    config.first = 1 + (seed >> 8) % 16;
    config.chunk = 1 + (seed >> 12) % 16;
    config.chunk_seed = seed | 1;
    check_chunks(data, size, &config, &whole, "walk with data in chunks of random sizes");
    if (size <= 256) {
        config.first = 1;
        config.chunk = 1;
        config.chunk_seed = 0;
        check_chunks(data, size, &config, &whole, "walk with data byte per byte");
    }
    trace_free(&whole);
}

static int sign(int value) {
    return value < 0 ? -1 : (value > 0 ? 1 : 0);
}

/* Content split in 2 strings, without NUL */
static void check_helpers(const unsigned char* data, size_t size, unsigned seed) {
    const size_t split = size ? seed % size : 0;
    const unsigned n = (seed >> 8) % 40;
    char* a = (char*)malloc(split + 1);
    char* b = (char*)malloc(size - split + 1);
    const char* expected;
    tfsjson_string s, found;
    if (!a || !b) {
        abort();
    }
    memcpy(a, data, split);
    a[split] = '\0';
    memcpy(b, data + split, size - split);
    b[size - split] = '\0';
    if (strlen(b) > 4) {
        b[seed % 5] = '\0';
    }
    s.buf = a;
    s.len = (unsigned)strlen(a);
    s.flags = 0;
    if (sign(tfsjson_strcmp_charp(s, b)) != sign(strcmp(a, b))) {
        fail("tfsjson_strcmp_charp", NULL, NULL);
    }
    if (sign(tfsjson_strncmp_charp(s, b, n)) != sign(strncmp(a, b, n))) {
        fail("tfsjson_strncmp_charp", NULL, NULL);
    }
    expected = strstr(a, b);
    found = tfsjson_strstr_charp(s, b);
    if (found.buf != expected || found.len != (expected ? strlen(expected) : 0)) {
        fail("tfsjson_strstr_charp", NULL, NULL);
    }
    free(a);
    free(b);
}

/* End of the data known at the start or only at the end */
static void check_finish(const unsigned char* data, size_t size, unsigned seed) {
    trace whole, chunked;
    trace_init(&whole);
    trace_init(&chunked);
    if (json_walk_finish(data, size, 0, &whole)) {
        fail("walk with finish at the start", NULL, &whole);
    }
    if (json_walk_finish(data, size, seed | 1, &chunked) || whole.len != chunked.len || memcmp(whole.buf, chunked.buf, whole.len)) {
        fail("walk with feed, and finish at the end", &whole, &chunked);
    }
    trace_free(&chunked);
    trace_free(&whole);
}

/* Conversions compared with the C library */
static void check_numbers(const unsigned char* data, size_t size) {
    char text[512];
    char* end;
    tfsjson_string s;
    double value, expected;
    tfsjson_int64 integer;
    if (!size || size >= sizeof(text)) {
        return;
    }
    memcpy(text, data, size);
    text[size] = '\0';
    s.buf = (const char*)data;
    s.len = (unsigned)size;
    s.flags = 0;
    if (!tfsjson_to_double(&s, &value)) {
        expected = strtod(text, &end);
        while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r') {
            end++;
        }
        if (value != expected || end != text + size) {
            fail("tfsjson_to_double", NULL, NULL);
        }
    }
    else if (strspn(text, "0123456789") == size && size < 300) {
        fail("tfsjson_to_double (not converted)", NULL, NULL);
    }
    if (!tfsjson_to_int64(&s, &integer)) {
        if (integer != (tfsjson_int64)strtoll(text, NULL, 10)) {
            fail("tfsjson_to_int64", NULL, NULL);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const unsigned seed = hash(data, size);
    trace chaos;
    int mode;

    for (mode = 0; mode < walk_mode_max; mode++) {
        if (mode != walk_enter && mode != walk_mixed) { /* Same as walk_tree */
            check_walk(data, size, mode, seed + (unsigned)mode);
        }
    }

    trace_init(&chaos);
    if (json_walk_chaos(data, size, seed, &chaos)) {
        fail("walk with random calls", NULL, &chaos);
    }
    trace_free(&chaos);

    check_helpers(data, size, seed);
    check_finish(data, size, seed);
    check_numbers(data, size);
    return 0;
}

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
 * Fuzz target (libFuzzer interface)
 *
 * For each input, with sanitizers catching memory and undefined behavior issues:
 * - all walk modes, with all data at once and with data in chunks (random
 *   sizes, byte per byte for small inputs): traces must be the same
 * - walk with random calls and random buffer refills
 * - string helpers compared to naive implementations
 * - if built with TFSXML_FUZZ_REFERENCE, traces compared to the ones of a
 *   reference implementation (e.g. previous release), see Fuzz_Reference.c,
 *   except the intended changes (see "Intended changes" below)
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest/RegressionTest.h"
#include "tfsxml/tfsxml.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef TFSXML_FUZZ_REFERENCE
int ref_walk(const unsigned char* data, size_t size, const walk_config* config, trace* out);
#endif

static void fail(const char* what, const trace* expected, const trace* got) {
    fprintf(stderr, "\n==== tfsxml fuzz check failed: %s\n", what);
    if (expected) {
        fprintf(stderr, "==== expected:\n%s\n", expected->buf ? expected->buf : "");
    }
    if (got) {
        fprintf(stderr, "==== got:\n%s\n", got->buf ? got->buf : "");
    }
    abort();
}

static int same(const trace* a, const trace* b) {
    return a->len == b->len && (!a->len || !memcmp(a->buf, b->buf, a->len));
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

#ifdef TFSXML_FUZZ_REFERENCE
/* Position after "need more data" at the end of the walk is not compared (may differ between versions) */
static void normalize_end(trace* t) {
    size_t end_line, last_line;
    if (t->len < 2) {
        return;
    }
    end_line = t->len - 1;
    while (end_line && t->buf[end_line - 1] != '\n') {
        end_line--;
    }
    if (!end_line || strncmp(t->buf + end_line, "end ", 4)) {
        return;
    }
    last_line = end_line - 1;
    while (last_line && t->buf[last_line - 1] != '\n') {
        last_line--;
    }
    {
        const char* at = strstr(t->buf + last_line, " 1 @");
        if (at && at < t->buf + end_line) {
            size_t cut = (size_t)(at - t->buf) + 2;
            t->len = cut;
            t->buf[cut] = '\0';
            trace_puts(t, "\nend ?\n");
        }
    }
}

/** -------------------------------------------------------------------------
        Intended changes

    A rule removes from the comparison only what is changed on purpose, all
    other differences are still failures. A rule is used only if the reference
    has the old behavior (checked with a small content), so it has no effect
    anymore when the reference has the change, and can then be removed.
------------------------------------------------------------------------- **/

/* tfsxml_value does not wait for the end of the element: other position until
 * the next element, and value available where more data was needed */
static int rule_value;

/* tfsxml_decode keeps CDATA sections in attribute values */
static int rule_attribute_cdata;

/* A DOCTYPE may contain ">" in quoted strings and in its internal subset */
static int rule_doctype;

/* tfsxml_init needs more data if there is only a BOM and whitespaces (the content was refused) */
static int rule_init;

/* Return 1 if the content has a DOCTYPE with a quote or an internal subset before the first ">" */
static int has_complex_doctype(const unsigned char* data, size_t size) {
    static const char doctype[] = "<!DOCTYPE";
    size_t i, j;
    for (i = 0; i + 9 <= size; i++) {
        if (!memcmp(data + i, doctype, 9)) {
            for (j = i + 9; j < size && data[j] != '>'; j++) {
                if (data[j] == '[' || data[j] == '"' || data[j] == '\'') {
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* Return 1 if the trace of the reference contains the text */
static int reference_has(const char* xml, int mode, const char* text) {
    walk_config config;
    trace t;
    int result;
    memset(&config, 0, sizeof(config));
    config.mode = mode;
    trace_init(&t);
    ref_walk((const unsigned char*)xml, strlen(xml), &config, &t);
    result = strstr(t.buf, text) != NULL;
    trace_free(&t);
    return result;
}

static void rules_init(void) {
    static int is_init;
    if (is_init) {
        return;
    }
    is_init = 1;
    rule_value = reference_has("<a>1<b/></a>", walk_value, "value 0 \"1\" @12\n");
    if (rule_value) {
        fputs("Intended change not compared: position after tfsxml_value, tfsxml_value without the end of the element\n", stderr);
    }
    rule_attribute_cdata = reference_has("<a b=\"&amp;<![CDATA[c]]>\"/>", walk_tree, " -> \"&c\" @");
    if (rule_attribute_cdata) {
        fputs("Intended change not compared: decoding of attribute values with a CDATA section\n", stderr);
    }
    rule_init = reference_has(" ", walk_tree, "init -1\n");
    if (rule_init) {
        fputs("Intended change not compared: tfsxml_init with only a BOM and whitespaces\n", stderr);
    }
    rule_doctype = reference_has("<!DOCTYPE a [<!ELEMENT a ANY>]><a/>", walk_tree, "ANY\" @");
    if (rule_doctype) {
        fputs("Intended change not compared: contents having a DOCTYPE with a quote or an internal subset\n", stderr);
    }
}

static int starts_with(const char* s, const char* begin) {
    return !strncmp(s, begin, strlen(begin));
}

/* Remove what is not compared, line per line */
static void rules_apply(trace* t) {
    trace out;
    char* line = t->buf;
    int is_after_value = 0;
    if (!rule_value && !rule_attribute_cdata) {
        return;
    }
    trace_init(&out);
    while (line && *line) {
        char* end = strchr(line, '\n');
        char* call = line + strspn(line, " ");
        char* position;
        *end = '\0';
        position = strrchr(line, '@');
        if (starts_with(call, "value 0 ")) {
            is_after_value = 1;
        }
        else if (!starts_with(call, "value -1 ") && !starts_with(call, "enter -1 ") && !starts_with(call, "attr -1 ")) {
            is_after_value = 0;
        }
        if (rule_attribute_cdata && position && starts_with(call, "attr 0 ") && strstr(call, "<![CDATA[")) {
            char* decoded = strstr(call, "\" -> \"");
            trace_append(&out, line, (size_t)((decoded ? decoded + 1 : position - 1) - line));
            trace_puts(&out, " -> ? ");
            trace_puts(&out, position);
        }
        else if (rule_value && position && is_after_value) {
            trace_append(&out, line, (size_t)(position + 1 - line));
            trace_puts(&out, "?");
        }
        else {
            trace_puts(&out, line);
        }
        trace_puts(&out, "\n");
        line = end + 1;
    }
    trace_free(t);
    *t = out;
}

/* Return 1 if the only difference is a value available where the reference needs more data (end of its trace) */
static int is_value_available(const trace* reference, const trace* got) {
    static const char incomplete[] = "value 1\nend ?\n";
    static const char available[] = "value 0 ";
    size_t same_len;
    if (!rule_value || reference->len < sizeof(incomplete) - 1) {
        return 0;
    }
    same_len = reference->len - (sizeof(incomplete) - 1);
    return !strcmp(reference->buf + same_len, incomplete)
        && got->len > same_len + sizeof(available) - 1
        && !memcmp(reference->buf, got->buf, same_len)
        && !memcmp(got->buf + same_len, available, sizeof(available) - 1);
}
#endif

static void check_walk(const unsigned char* data, size_t size, int mode, unsigned seed) {
    walk_config config;
    trace whole, chunked;
    memset(&config, 0, sizeof(config));
    config.mode = mode;
    config.seed = seed;
    trace_init(&whole);
    trace_init(&chunked);

    if (walk(data, size, &config, &whole)) {
        fail("walk with all data at once", NULL, &whole);
    }

    /* Random chunk sizes */
    config.first = 1 + (seed >> 8) % 16;
    config.chunk = 1 + (seed >> 12) % 16;
    config.chunk_seed = seed | 1;
    if (walk(data, size, &config, &chunked) || !same(&whole, &chunked)) {
        fail("walk with data in chunks of random sizes", &whole, &chunked);
    }

    /* Byte per byte */
    if (size <= 256) {
        chunked.len = 0;
        config.first = 1;
        config.chunk = 1;
        config.chunk_seed = 0;
        if (walk(data, size, &config, &chunked) || !same(&whole, &chunked)) {
            fail("walk with data byte per byte", &whole, &chunked);
        }
    }

#ifdef TFSXML_FUZZ_REFERENCE
    if ((!rule_doctype || !has_complex_doctype(data, size)) && (!rule_init || !starts_with(whole.buf, "init 1\n"))) {
        trace reference;
        trace_init(&reference);
        memset(&config, 0, sizeof(config));
        config.mode = mode;
        config.seed = seed;
        ref_walk(data, size, &config, &reference);
        normalize_end(&reference);
        normalize_end(&whole);
        rules_apply(&reference);
        rules_apply(&whole);
        if (!same(&reference, &whole) && !is_value_available(&reference, &whole)) {
            fail("walk compared to the reference implementation", &reference, &whole);
        }
        trace_free(&reference);
    }
#endif

    trace_free(&chunked);
    trace_free(&whole);
}

/* Naive implementations of the helpers */
static int sign(int value) {
    return value < 0 ? -1 : (value > 0 ? 1 : 0);
}

static int naive_strncmp(const unsigned char* a, size_t a_len, const unsigned char* b, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        int ca = i < a_len ? a[i] : -1; /* End of a is lower than any byte */
        int cb = b[i] ? b[i] : -2;      /* End of b is lower than any byte and than end of a */
        if (ca == -1 && cb == -2) {
            return 0;
        }
        if (ca == -1) {
            return -1;
        }
        if (cb == -2) {
            return 1;
        }
        if (ca != cb) {
            return ca - cb;
        }
    }
    return 0;
}

static void check_helpers(const unsigned char* data, size_t size, unsigned seed) {
    size_t split, b_len, i;
    char* b;
    tfsxml_string a, found;
    unsigned n;
    int expected;

    if (size < 2) {
        return;
    }
    split = seed % size;
    b_len = size - split;
    if (b_len > 32) {
        b_len = 32;
    }
    b = (char*)malloc(b_len + 1);
    if (!b) {
        abort();
    }
    memcpy(b, data + split, b_len);
    b[b_len] = '\0';
    b_len = strlen(b);
    a.buf = (const char*)data;
    a.len = (unsigned)split;
    a.flags = 0;

    /* strcmp */
    expected = naive_strncmp(data, split, (const unsigned char*)b, split + b_len + 1);
    if (sign(tfsxml_strcmp_charp(a, b)) != sign(expected)) {
        fail("tfsxml_strcmp_charp", NULL, NULL);
    }

    /* strncmp */
    n = (seed >> 8) % 40;
    expected = naive_strncmp(data, split, (const unsigned char*)b, n);
    if (sign(tfsxml_strncmp_charp(a, b, n)) != sign(expected)) {
        fail("tfsxml_strncmp_charp", NULL, NULL);
    }

    /* strstr */
    found = tfsxml_strstr_charp(a, b);
    for (i = 0; i + b_len <= split; i++) {
        if (!memcmp(data + i, b, b_len)) {
            break;
        }
    }
    if (i + b_len <= split) {
        if (found.buf != (const char*)data + i || found.len != split - i) {
            fail("tfsxml_strstr_charp (found)", NULL, NULL);
        }
    }
    else if (found.buf || found.len) {
        fail("tfsxml_strstr_charp (not found)", NULL, NULL);
    }

    /* Namespaces in names: local name after the last ":", prefix before it */
    {
        size_t colon = split; /* Position after the last ":", 0 if none */
        tfsxml_string local, prefix;
        while (colon && data[colon - 1] != ':') {
            colon--;
        }
        local = tfsxml_local_name(a);
        if (local.buf != (const char*)data + colon || local.len != split - colon) {
            fail("tfsxml_local_name", NULL, NULL);
        }
        prefix = tfsxml_prefix(a);
        if (colon ? (prefix.buf != (const char*)data || prefix.len != colon - 1) : (prefix.buf || prefix.len)) {
            fail("tfsxml_prefix", NULL, NULL);
        }
        expected = naive_strncmp(data + colon, split - colon, (const unsigned char*)b, split + b_len + 1);
        if (sign(tfsxml_strcmp_local_charp(a, b)) != sign(expected)) {
            fail("tfsxml_strcmp_local_charp", NULL, NULL);
        }
        expected = naive_strncmp(data, colon ? colon - 1 : 0, (const unsigned char*)b, split + b_len + 1);
        if (sign(tfsxml_strcmp_prefix_charp(a, b)) != sign(expected)) {
            fail("tfsxml_strcmp_prefix_charp", NULL, NULL);
        }
    }

    free(b);
}

/* End of the data known at the start or only at the end */
static void check_finish(const unsigned char* data, size_t size, unsigned seed) {
    trace whole, chunked;
    trace_init(&whole);
    trace_init(&chunked);
    if (walk_finish(data, size, 0, &whole)) {
        fail("walk with finish at the start", NULL, &whole);
    }
    if (walk_finish(data, size, seed | 1, &chunked) || !same(&whole, &chunked)) {
        fail("walk with feed, and finish at the end", &whole, &chunked);
    }
    trace_free(&chunked);
    trace_free(&whole);
}

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    unsigned seed = hash(data, size);
    int mode;
    trace chaos;

#ifdef TFSXML_FUZZ_REFERENCE
    rules_init();
#endif

    for (mode = 0; mode < walk_mode_max; mode++) {
        check_walk(data, size, mode, seed + (unsigned)mode);
    }

    trace_init(&chaos);
    if (walk_chaos(data, size, seed, &chaos)) {
        fail("walk with random calls", NULL, &chaos);
    }
    trace_free(&chaos);

    check_helpers(data, size, seed);
    check_finish(data, size, seed);
    return 0;
}

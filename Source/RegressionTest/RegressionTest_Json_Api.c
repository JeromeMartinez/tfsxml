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
 * Unit tests of the tfsjson functions not covered by the traces of JSON files
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest.h"
#include "tfsjson/tfsjson.h"
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(COND) check_result((COND) ? 1 : 0, #COND, __LINE__)

static void check_result(int ok, const char* text, int line) {
    if (!ok) {
        printf("FAILED: %s (RegressionTest_Json_Api.c:%d)\n", text, line);
        fflush(stdout);
        failures++;
    }
}

static tfsjson_string p, n, v;

static int start(const char* json) {
    return tfsjson_init(&p, json, (unsigned)strlen(json), 0);
}

/* Next element, with its name (NULL if no name) and type */
static int next_is(const char* name, tfsjson_type_t type) {
    memset(&n, 0xA5, sizeof(n));
    return !tfsjson_next(&p, &n) && tfsjson_type(&n) == type
        && (name ? n.buf && !tfsjson_strcmp_charp(n, name) : !n.buf && !n.len);
}

static int value_is(const char* value, tfsjson_type_t type) {
    memset(&v, 0xA5, sizeof(v));
    return !tfsjson_value(&p, &v) && tfsjson_type(&v) == type && !tfsjson_strcmp_charp(v, value);
}

static void decode_append(void* s, const char* buf, unsigned len) {
    trace_append((trace*)s, buf, len);
}

/* Decoded value of the item of an array */
static int decode_is(const char* json, const char* expected, size_t expected_len) {
    trace out;
    int ok;
    trace_init(&out);
    ok = !start(json) && !tfsjson_next(&p, &n) && !tfsjson_enter(&p) && !tfsjson_next(&p, &n) && !tfsjson_value(&p, &v);
    if (ok) {
        tfsjson_decode(&out, &v, decode_append);
        ok = out.len == expected_len && (!expected_len || !memcmp(out.buf, expected, expected_len));
    }
    trace_free(&out);
    return ok;
}
#define DECODE(ENCODED, EXPECTED) CHECK(decode_is("[\"" ENCODED "\"]", EXPECTED, sizeof(EXPECTED) - 1))

static int sign(int value) {
    return value < 0 ? -1 : (value > 0 ? 1 : 0);
}

static tfsjson_string make(const char* s) {
    tfsjson_string r;
    r.buf = s;
    r.len = (unsigned)strlen(s);
    r.flags = 0;
    return r;
}

static void test_init(void) {
    CHECK(tfsjson_init(&p, "1 ", 2, 1) == -1); /* Version */
    CHECK(start("") == 1);
    CHECK(start(" \r\n\t") == 1);
    CHECK(start("\xEF\xBB") == 1);
    CHECK(start("\xEF\xBB\xBF") == 1);
    CHECK(start("<a/>") == -1);
    CHECK(start("}") == -1);
    CHECK(start("\xEF\xBB\xBF {}") == 0 && p.len == 2);
    CHECK(start("[") == 0);
    CHECK(start("-") == 0);
}

static void test_strings(void) {
    static const char* const strings[] = { "", "a", "b", "ab", "aab", "\xE9", "abab" };
    size_t i, j;
    unsigned c;
    for (i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
        for (j = 0; j < sizeof(strings) / sizeof(strings[0]); j++) {
            const char* found = strstr(strings[i], strings[j]);
            const tfsjson_string s = tfsjson_strstr_charp(make(strings[i]), strings[j]);
            CHECK(sign(tfsjson_strcmp_charp(make(strings[i]), strings[j])) == sign(strcmp(strings[i], strings[j])));
            for (c = 0; c < 6; c++) {
                CHECK(sign(tfsjson_strncmp_charp(make(strings[i]), strings[j], c)) == sign(strncmp(strings[i], strings[j], c)));
            }
            CHECK(s.buf == found && s.len == (found ? strlen(found) : 0));
        }
    }
}

static void test_decode(void) {
    DECODE("", "");
    DECODE("abc", "abc");
    DECODE("\\\"\\\\\\/\\b\\f\\n\\r\\t", "\"\\/\b\f\n\r\t");
    DECODE("a\\nb", "a\nb");
    DECODE("\\u0041\\u00e9\\u20AC", "A\xC3\xA9\xE2\x82\xAC");
    DECODE("\\u0000", "\0");
    DECODE("\\ud83d\\ude00", "\xF0\x9F\x98\x80");
    DECODE("\\uDBFF\\uDFFF", "\xF4\x8F\xBF\xBF");
    DECODE("\\uD800", "\xEF\xBF\xBD");             /* Lone surrogates */
    DECODE("\\uD800a", "\xEF\xBF\xBD" "a");
    DECODE("\\uDC00\\uD800", "\xEF\xBF\xBD\xEF\xBF\xBD");
    DECODE("\\uD800\\u0041", "\xEF\xBF\xBD" "A");
    DECODE("\\x\\u12\\u12G4", "\\x\\u12\\u12G4"); /* Invalid, kept as is */
    CHECK(decode_is("[-1.5e+3]", "-1.5e+3", 7));
}

static void test_sequences(void) {
    static const char json[] = "{\"a\":{\"b\":[1,\"x]\"],\"c\":2},\"z\":3}";
    const unsigned len = (unsigned)(sizeof(json) - 1);
    unsigned cut;

    /* Objects, arrays, values */
    CHECK(!start("{\"a\" : [1, true], \"b\":null, \"c\":{}}"));
    CHECK(next_is(NULL, TFSJSON_OBJECT));
    CHECK(!tfsjson_enter(&p));
    CHECK(next_is("a", TFSJSON_ARRAY));
    CHECK(tfsjson_value(&p, &v) == -1); /* No value, it can still be entered */
    CHECK(!tfsjson_enter(&p));
    CHECK(tfsjson_enter(&p) == -1);
    CHECK(next_is(NULL, TFSJSON_NUMBER));
    CHECK(tfsjson_enter(&p) == -1);     /* Not an object or array, value is still available */
    CHECK(value_is("1", TFSJSON_NUMBER));
    CHECK(tfsjson_value(&p, &v) == -1);
    CHECK(next_is(NULL, TFSJSON_BOOLEAN));
    CHECK(value_is("true", TFSJSON_BOOLEAN));
    CHECK(tfsjson_next(&p, &n) == -1);
    CHECK(next_is("b", TFSJSON_NULL));
    CHECK(next_is("c", TFSJSON_OBJECT)); /* Value of b is skipped */
    CHECK(tfsjson_next(&p, &n) == -1);
    CHECK(tfsjson_next(&p, &n) == -1);   /* Only one root value */
    CHECK(!p.len);

    /* A string item is not a name */
    CHECK(!start("[\"a\",\"b\"]"));
    CHECK(next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p));
    CHECK(next_is(NULL, TFSJSON_STRING) && value_is("a", TFSJSON_STRING));
    CHECK(next_is(NULL, TFSJSON_STRING) && value_is("b", TFSJSON_STRING));
    CHECK(tfsjson_next(&p, &n) == -1);

    /* The end of a number is known only with the next byte */
    CHECK(!start("12") && next_is(NULL, TFSJSON_NUMBER));
    CHECK(tfsjson_value(&p, &v) == 1);
    CHECK(!start("12\n") && next_is(NULL, TFSJSON_NUMBER) && value_is("12", TFSJSON_NUMBER));

    /* No element is entered */
    CHECK(!start("[1]"));
    CHECK(tfsjson_leave(&p) == -1);
    CHECK(next_is(NULL, TFSJSON_ARRAY));
    CHECK(tfsjson_leave(&p) == -1);
    CHECK(!tfsjson_enter(&p));
    CHECK(!tfsjson_leave(&p));
    CHECK(tfsjson_leave(&p) == -1);

    /* tfsjson_leave after a skip interrupted at any place, by tfsjson_next then by tfsjson_leave */
    for (cut = 1; cut <= len; cut++) {
        int step, result = 0;
        tfsjson_init(&p, json, cut, 0);
        for (step = 0; step < 7; step++) {
            for (;;) {
                result = step & 1 ? tfsjson_enter(&p) : tfsjson_next(&p, &n);
                if (result != 1 || p.buf + p.len == json + len) {
                    break;
                }
                p.len++;
            }
            CHECK(!result);
        }
        /* In b, first item, not consumed */
        if (tfsjson_next(&p, &n) != 1) {
            continue;
        }
        while ((result = tfsjson_leave(&p)) == 1 && p.buf + p.len != json + len) {
            p.len++;
        }
        CHECK(!result);
        p.len = (unsigned)(json + len - p.buf);
        CHECK(next_is("c", TFSJSON_NUMBER));
        CHECK(!tfsjson_leave(&p));
        CHECK(next_is("z", TFSJSON_NUMBER));
        CHECK(tfsjson_next(&p, &n) == -1);
    }

    /* Malformed content: no more element, the parser does not advance */
    CHECK(!start("[1 2]") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p));
    CHECK(next_is(NULL, TFSJSON_NUMBER));
    CHECK(tfsjson_next(&p, &n) == -1 && p.len == 2);
    CHECK(tfsjson_next(&p, &n) == -1 && p.len == 2);
    CHECK(!start("[nul]") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p));
    CHECK(next_is(NULL, TFSJSON_NULL));
    CHECK(tfsjson_value(&p, &v) == -1 && p.len == 4);
}

/* The nesting level is limited, the limit must be reported */
static void test_depth(void) {
    trace t;
    int i, depth = 0;
    trace_init(&t);
    for (i = 0; i < 20000; i++) {
        trace_puts(&t, "[");
    }
    CHECK(!start(t.buf));
    while (!tfsjson_next(&p, &n) && !tfsjson_enter(&p)) {
        depth++;
    }
    CHECK(depth == 16383);
    CHECK(!start(t.buf) && !tfsjson_next(&p, &n));
    CHECK(tfsjson_next(&p, &n) == -1);
    trace_free(&t);
}

int test_json_api(void) {
    failures = 0;
    test_init();
    test_strings();
    test_decode();
    test_sequences();
    test_depth();
    return failures;
}

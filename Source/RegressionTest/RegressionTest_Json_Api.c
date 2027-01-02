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
#include <stdlib.h>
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

static tfsjson_parser p;
static tfsjson_string n, v;

static int start(const char* json) {
    memset(&p, 0xA5, sizeof(p)); /* The caller does not initialize it */
    return tfsjson_init(&p, json, (unsigned)strlen(json), 0);
}

/* Next element, with its name (NULL if no name) and type */
static int next_is(const char* name, tfsjson_type_t type) {
    memset(&n, 0xA5, sizeof(n));
    return !tfsjson_next(&p, &n) && tfsjson_type(&n) == type
        && (name ? n.buf && !tfsjson_strcmp_charp(n, name) : !n.buf && !n.len);
}

/* End of the current level with this bracket, or content refused if NULL */
static int end_is(const char* bracket) {
    memset(&n, 0xA5, sizeof(n));
    return tfsjson_next(&p, &n) == -1 && !tfsjson_type(&n) && (bracket ? n.buf && !tfsjson_strcmp_charp(n, bracket) : !n.buf && !n.len);
}

static int value_is(const char* value, tfsjson_type_t type) {
    memset(&v, 0xA5, sizeof(v));
    return !tfsjson_value(&p, &v) && tfsjson_type(&v) == type && !tfsjson_strcmp_charp(v, value);
}

static void decode_append(void* s, const char* buf, size_t len) {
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
    r.len = strlen(s);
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

    /* Refused content, the next functions can be called */
    memset(&p, 0xFF, sizeof(p));
    CHECK(tfsjson_init(&p, "a", 1, 0) == -1 && tfsjson_finish(&p) == 1 && tfsjson_next(&p, &n) == -1);
    memset(&p, 0xFF, sizeof(p));
    CHECK(tfsjson_init(&p, " ", 1, 0) == 1 && tfsjson_finish(&p) == 0 && tfsjson_next(&p, &n) == -1);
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
    CHECK(end_is("}"));
    CHECK(tfsjson_next(&p, &n) == 1);    /* Other root value */
    CHECK(!p.len);

    /* Several root values, same as with tfsxml */
    CHECK(!start("{\"a\":1}\n[2]\n\"b\" 3 "));
    CHECK(next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p) && next_is("a", TFSJSON_NUMBER) && end_is("}"));
    CHECK(next_is(NULL, TFSJSON_ARRAY));
    CHECK(next_is(NULL, TFSJSON_STRING) && value_is("b", TFSJSON_STRING));
    CHECK(next_is(NULL, TFSJSON_NUMBER) && value_is("3", TFSJSON_NUMBER));
    CHECK(tfsjson_next(&p, &n) == 1 && !p.len);
    CHECK(!start("[1]]2 ") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_NUMBER) && end_is("]"));
    CHECK(end_is("]")); /* Junk */
    CHECK(next_is(NULL, TFSJSON_NUMBER) && value_is("2", TFSJSON_NUMBER));
    CHECK(!start("[1] } 2 ") && next_is(NULL, TFSJSON_ARRAY) && end_is("}") && next_is(NULL, TFSJSON_NUMBER) && value_is("2", TFSJSON_NUMBER) && !tfsjson_finish(&p));
    CHECK(!start("1,2 ") && next_is(NULL, TFSJSON_NUMBER) && value_is("1", TFSJSON_NUMBER) && end_is(NULL) && end_is(NULL) && p.len == 3);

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
    CHECK(end_is(NULL) && p.len == 2);
    CHECK(end_is(NULL) && p.len == 2);
    CHECK(!start("[nul]") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p));
    CHECK(next_is(NULL, TFSJSON_NULL));
    CHECK(tfsjson_value(&p, &v) == -1 && p.len == 4);
}

/* Checks done with the type of the entered elements */
static void test_types(void) {
    int depth, i;

    CHECK(!start("[1}") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_NUMBER));
    CHECK(end_is("}") && !p.len); /* Any closing bracket closes the current level */
    CHECK(!start("{\"a\":1]") && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p) && next_is("a", TFSJSON_NUMBER));
    CHECK(tfsjson_next(&p, &n) == -1 && !p.len);
    CHECK(!start("{\"a\":[1},\"b\":2}") && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p) && next_is("a", TFSJSON_ARRAY) && !tfsjson_enter(&p));
    CHECK(next_is(NULL, TFSJSON_NUMBER) && tfsjson_next(&p, &n) == -1);
    CHECK(next_is("b", TFSJSON_NUMBER) && value_is("2", TFSJSON_NUMBER) && tfsjson_next(&p, &n) == -1 && !p.len);
    CHECK(!start("{\"a\":[1},\"b\":2}") && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p) && next_is("a", TFSJSON_ARRAY));
    CHECK(next_is("b", TFSJSON_NUMBER) && value_is("2", TFSJSON_NUMBER) && tfsjson_next(&p, &n) == -1 && !p.len); /* Same if skipped */
    CHECK(!start("[1,]") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_NUMBER) && end_is("]") && !p.len);
    CHECK(!start("{\"a\":1 , }") && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p) && next_is("a", TFSJSON_NUMBER) && end_is("}") && !p.len);
    CHECK(!start("[1,,2]") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_NUMBER) && end_is(NULL) && end_is(NULL) && p.len == 3);
    CHECK(!start("[,1]") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && end_is(NULL) && p.len == 3);
    CHECK(!start("[\"a\":1]") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_STRING));
    CHECK(end_is(NULL));
    /* Members without name or without value are values without name */
    CHECK(!start("{1,\"a\",\"b\":2,\"c\" , [3],\"d\"}") && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p));
    CHECK(next_is(NULL, TFSJSON_NUMBER) && value_is("1", TFSJSON_NUMBER));
    CHECK(next_is(NULL, TFSJSON_STRING) && value_is("a", TFSJSON_STRING));
    CHECK(next_is("b", TFSJSON_NUMBER) && value_is("2", TFSJSON_NUMBER));
    CHECK(next_is(NULL, TFSJSON_STRING)); /* Skipped */
    CHECK(next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_NUMBER) && end_is("]"));
    CHECK(next_is(NULL, TFSJSON_STRING) && value_is("d", TFSJSON_STRING) && end_is("}") && !p.len);
    CHECK(!start("{\"a\":}") && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p) && end_is(NULL) && p.len == 5);

    /* Types of all levels are not kept, valid content must be parsed at any depth: {"a":[{"a":[...1],"b":["c"]},"d"],"b":["c"]} */
    for (depth = 1; depth < 12; depth++) {
        trace t;
        trace_init(&t);
        for (i = 0; i < depth; i++) {
            trace_puts(&t, i & 1 ? "[" : "{\"a\":");
        }
        trace_puts(&t, "1");
        for (i = depth; i--;) {
            trace_puts(&t, i & 1 ? ",\"d\",[]]" : ",\"b\":[\"c\"]}");
        }
        CHECK(!start(t.buf) && next_is(NULL, TFSJSON_OBJECT));
        for (i = 0; i < depth; i++) {
            CHECK(!tfsjson_enter(&p));
            CHECK(next_is(i & 1 ? NULL : "a", i == depth - 1 ? TFSJSON_NUMBER : (i & 1 ? TFSJSON_OBJECT : TFSJSON_ARRAY)));
        }
        for (i = depth; i--;) {
            CHECK(next_is(i & 1 ? NULL : "b", i & 1 ? TFSJSON_STRING : TFSJSON_ARRAY));
            if (i & 1) {
                CHECK(value_is("d", TFSJSON_STRING));
                CHECK(next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p));
            }
            else {
                CHECK(!tfsjson_enter(&p) && next_is(NULL, TFSJSON_STRING) && value_is("c", TFSJSON_STRING));
            }
            CHECK(tfsjson_next(&p, &n) == -1);
            CHECK(tfsjson_next(&p, &n) == -1);
        }
        CHECK(!p.len);
        trace_free(&t);
    }
}

/* Long string byte per byte: the search of its end is resumed */
static void test_long_string(void) {
    static const char* const repeated[] = { "a", "\\\"", "\\\\", "\\\\\\\"b" };
    size_t i;
    for (i = 0; i < sizeof(repeated) / sizeof(repeated[0]); i++) {
        trace t;
        int result, other;
        trace_init(&t);
        trace_puts(&t, "[\"");
        while (t.len < 5000) {
            trace_puts(&t, repeated[i]);
        }
        trace_puts(&t, "\",2]");
        for (other = 0; other < 2; other++) {
            CHECK(!tfsjson_init(&p, t.buf, 3, 0) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_STRING));
            while ((result = tfsjson_value(&p, &v)) == 1 && p.buf + p.len < t.buf + t.len) {
                if (other) {
                    CHECK(tfsjson_enter(&p) == -1); /* No impact */
                }
                p.len++;
            }
            CHECK(!result && v.buf == t.buf + 2 && v.len == t.len - 6 && p.len == 0);
            p.len = 3;
            CHECK(next_is(NULL, TFSJSON_NUMBER) && value_is("2", TFSJSON_NUMBER));
        }
        trace_free(&t);
    }
}

/* Same with names, numbers, and spaces around the colon: result is the same as with all data at once */
static void test_long_names(void) {
    static const char* const contents[][3] = {
        { "{\"",      "a",      "\" : 1,\"b\":2}" },
        { "{\"",      "\\\"",   "\":1,\"b\":2}" },
        { "{\"a\"",   " ",      ":1,\"b\":2}" },
        { "{\"a\": ", " ",      "1,\"b\":2}" },
        { "{\"a\"",   "\n",     "1,\"b\":2}" }, /* Malformed */
        { "{\"a\":",  "1",      ",\"b\":2}" },
        { "[",        "1",      ",2]" }
    };
    size_t i;
    for (i = 0; i < sizeof(contents) / sizeof(contents[0]); i++) {
        trace t;
        tfsjson_string strings[2][6];
        int pass, results[2][6], with_value;
        trace_init(&t);
        trace_puts(&t, contents[i][0]);
        while (t.len < 10000) {
            trace_puts(&t, contents[i][1]);
        }
        trace_puts(&t, contents[i][2]);
        for (with_value = 0; with_value < 2; with_value++) {
            memset(strings, 0, sizeof(strings));
            for (pass = 0; pass < 2; pass++) {
                int step;
                CHECK(!tfsjson_init(&p, t.buf, pass ? 1 : (unsigned)t.len, 0) && next_is(NULL, *t.buf == '{' ? TFSJSON_OBJECT : TFSJSON_ARRAY) && !tfsjson_enter(&p));
                for (step = 0; step < 6; step++) {
                    for (;;) {
                        const int is_value = with_value && (step & 1);
                        const int result = is_value ? tfsjson_value(&p, &strings[pass][step]) : tfsjson_next(&p, &strings[pass][step]);
                        results[pass][step] = result;
                        if (result != 1 || p.buf + p.len == t.buf + t.len) {
                            break;
                        }
                        p.len++;
                    }
                }
            }
            for (pass = 0; pass < 6; pass++) {
                CHECK(results[0][pass] == results[1][pass]);
                if (!results[0][pass]) {
                    CHECK(strings[0][pass].buf == strings[1][pass].buf && strings[0][pass].len == strings[1][pass].len);
                    CHECK(tfsjson_type(&strings[0][pass]) == tfsjson_type(&strings[1][pass]) && !((strings[0][pass].flags ^ strings[1][pass].flags) & TFSJSON_ENCODED));
                }
            }
        }
        trace_free(&t);
    }
}

/* After malformed content: functions still return -1 without advancing, tfsjson_leave skips the end of the element */
static void test_after_malformed(void) {
    static const char* const contents[] = {
        "{\"a\":[1,,2],\"b\":2}",
        "{\"a\":[1 2],\"b\":2}",
        "{\"a\":{\"c\":},\"b\":2}",
        "{\"a\":[\"c\":1],\"b\":2}"
    };
    size_t i;
    for (i = 0; i < sizeof(contents) / sizeof(contents[0]); i++) {
        const char* buf;
        CHECK(!start(contents[i]) && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p));
        CHECK(!tfsjson_next(&p, &n) && !tfsjson_enter(&p));
        while (!tfsjson_next(&p, &n)) {
        }
        buf = p.buf;
        CHECK(p.len && end_is(NULL) && tfsjson_value(&p, &v) == -1 && tfsjson_enter(&p) == -1 && p.buf == buf);
        CHECK(!tfsjson_leave(&p));
        CHECK(next_is("b", TFSJSON_NUMBER) && value_is("2", TFSJSON_NUMBER) && tfsjson_next(&p, &n) == -1 && !p.len);
    }
}

/* The count of entered elements is limited, a deeper one is skipped */
static void test_depth(void) {
    static const int depths[] = { 1, 7, 2048, 1023, 1024, 100000 };
    char brackets[1024];
    trace t;
    int i, d;
    trace_init(&t);
    for (d = 0; d < (int)(sizeof(depths) / sizeof(*depths)); d++) {
        const int depth = depths[d];
        const int entered = depth < 1023 ? depth : 1023;
        t.len = 0;
        for (i = 0; i < depth; i++) {
            trace_puts(&t, "[");
        }
        for (i = 0; i < depth; i++) {
            trace_puts(&t, "]");
        }
        trace_puts(&t, "2 ");
        CHECK(!start(t.buf));
        for (i = 0; i < entered; i++) {
            CHECK(!tfsjson_next(&p, &n) && !tfsjson_enter(&p));
        }
        if (depth > entered) {
            CHECK(next_is(NULL, TFSJSON_ARRAY) && tfsjson_enter(&p) == -1);
        }
        for (i = 0; i < entered; i++) {
            CHECK(end_is("]"));
        }
        CHECK(next_is(NULL, TFSJSON_NUMBER) && value_is("2", TFSJSON_NUMBER));
        CHECK(!start(t.buf) && next_is(NULL, TFSJSON_ARRAY) && next_is(NULL, TFSJSON_NUMBER)); /* Skipped */
        CHECK(!start(t.buf) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && !tfsjson_leave(&p) && next_is(NULL, TFSJSON_NUMBER));
    }

    /* The skip is limited, the limit must be reported */
    t.len = 0;
    memset(brackets, '[', sizeof(brackets));
    for (i = 0; i < 1 << 13; i++) {
        trace_append(&t, brackets, sizeof(brackets));
    }
    CHECK(!start(t.buf) && next_is(NULL, TFSJSON_ARRAY) && end_is(NULL) && p.len == 1);
    CHECK(!start(t.buf) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && tfsjson_leave(&p) == -1 && p.len);
    trace_free(&t);
}

/** -------------------------------------------------------------------------
        Comparison, decoding in a buffer, conversions
------------------------------------------------------------------------- **/

static int int64_is(const char* s, tfsjson_int64 expected) {
    const tfsjson_string a = make(s);
    tfsjson_int64 result = 42;
    return !tfsjson_to_int64(&a, &result) && result == expected;
}

static int uint64_is(const char* s, tfsjson_uint64 expected) {
    const tfsjson_string a = make(s);
    tfsjson_uint64 result = 42;
    return !tfsjson_to_uint64(&a, &result) && result == expected;
}

static int double_is(const char* s, double expected) {
    const tfsjson_string a = make(s);
    double result = 42;
    return !tfsjson_to_double(&a, &result) && result == expected;
}

/* Result is not modified if the content is not converted */
static int is_not_number(const char* s, int with_double) {
    const tfsjson_string a = make(s);
    tfsjson_int64 i = 42;
    tfsjson_uint64 u = 42;
    double d = 42;
    return tfsjson_to_int64(&a, &i) == -1 && i == 42 && tfsjson_to_uint64(&a, &u) == -1 && u == 42
        && (!with_double || (tfsjson_to_double(&a, &d) == -1 && d == 42));
}

static int bool_is(const char* s, int expected) {
    const tfsjson_string a = make(s);
    int result = 42;
    return tfsjson_to_bool(&a, &result) == (expected == 42 ? -1 : 0) && result == expected;
}

static void test_conversions(void) {
    static const char* const not_numbers[] = {
        "", " ", "-", "+", "a", "1a", "a1", "--1", "+-1", "1 2", ".", "-.", "e1", "1e", "1e+", "1e1.5", "1.2.3", "0x10", "1,5", "inf", "nan", "null", "true"
    };
    static const char* const not_integers[] = { "1.0", "1e3", "0.5", "18446744073709551616", "99999999999999999999999" };
    const tfsjson_uint64 int64_max = ~(tfsjson_uint64)0 >> 1;
    const tfsjson_int64 int64_min = -(tfsjson_int64)int64_max - 1;
    tfsjson_string a;
    tfsjson_int64 i64 = 42;
    tfsjson_uint64 u64 = 42;
    double d = 42;
    int i;
    unsigned pos;

    CHECK(int64_is("0", 0) && int64_is("-0", 0) && int64_is("12", 12) && int64_is("-12", -12) && int64_is("+7", 7) && int64_is(" \t\r\n12 \n", 12) && int64_is("0012", 12));
    CHECK(int64_is("9223372036854775807", (tfsjson_int64)int64_max) && int64_is("-9223372036854775808", int64_min));
    CHECK(uint64_is("0", 0) && uint64_is("-0", 0) && uint64_is("18446744073709551615", ~(tfsjson_uint64)0));
    a = make("9223372036854775808");
    CHECK(tfsjson_to_int64(&a, &i64) == -1 && i64 == 42);
    a = make("-9223372036854775809");
    CHECK(tfsjson_to_int64(&a, &i64) == -1 && i64 == 42);
    a = make("-1");
    CHECK(tfsjson_to_uint64(&a, &u64) == -1 && u64 == 42);
    for (i = 0; i < (int)(sizeof(not_numbers) / sizeof(*not_numbers)); i++) {
        CHECK(is_not_number(not_numbers[i], 1));
    }
    for (i = 0; i < (int)(sizeof(not_integers) / sizeof(*not_integers)); i++) {
        CHECK(is_not_number(not_integers[i], 0));
    }
    a = make("12");
    a.buf = NULL;
    a.len = 0;
    CHECK(tfsjson_to_int64(&a, &i64) == -1 && tfsjson_to_uint64(&a, &u64) == -1 && tfsjson_to_double(&a, &d) == -1 && tfsjson_to_bool(&a, &i) == -1);

    CHECK(double_is("0", 0) && double_is("-0.0", 0) && double_is("0e999999999999", 0) && double_is("1", 1) && double_is("-1.5", -1.5) && double_is(".5", .5) && double_is("5.", 5) && double_is(" 12.25 ", 12.25));
    CHECK(double_is("1e3", 1000) && double_is("1E+3", 1000) && double_is("25e-2", .25) && double_is("0.1", .1) && double_is("3.14159", 3.14159) && double_is("1e22", 1e22));
    CHECK(double_is("1000000000000000000000000e-24", 1) && double_is("0.000000000000000000000000000001e30", 1));
    CHECK(double_is("1e-99999999999999999999", 0) && is_not_number("1e99999999999999999999", 1) && is_not_number("1e309", 1) && is_not_number("-1e400", 1));
#ifndef TFSJSON_NO_LIBC
    /* Rounding to the nearest */
    CHECK(double_is("0.30000000000000004", .30000000000000004) && double_is("123456789012345678", 123456789012345678.) && double_is("9007199254740993", 9007199254740992.));
    CHECK(double_is("9007199254740993.00000000000000000000000000000000001", 9007199254740994.));
    CHECK(double_is("1.7976931348623157e308", 1.7976931348623157e308) && double_is("2.2250738585072014e-308", 2.2250738585072014e-308) && double_is("1e23", 1e23));
#endif
    {
        /* Long numbers: 1 with a lot of 0 before or after, and a digit after the kept ones */
        trace t;
        trace_init(&t);
        for (i = 0; i < 1000; i++) {
            trace_puts(&t, "0");
        }
        trace_puts(&t, "1.");
        for (i = 0; i < 1000; i++) {
            trace_puts(&t, "0");
        }
        CHECK(double_is(t.buf, 1));
        trace_puts(&t, "e2");
        CHECK(double_is(t.buf, 100));
        t.len = 0;
        trace_puts(&t, "9007199254740993.");
        for (i = 0; i < 2000; i++) {
            trace_puts(&t, "0");
        }
        CHECK(double_is(t.buf, 9007199254740992.));
#ifndef TFSJSON_NO_LIBC
        trace_puts(&t, "1");
        CHECK(double_is(t.buf, 9007199254740994.));
#endif
        trace_free(&t);
    }

    CHECK(bool_is("true", 1) && bool_is("false", 0) && bool_is(" true\n", 1) && bool_is("", 42) && bool_is("TRUE", 42) && bool_is("truee", 42) && bool_is("tru", 42) && bool_is("2", 42));
    CHECK(bool_is("1", 42) && bool_is("0", 42) && bool_is("talse", 42) && bool_is("frue", 42) && bool_is("alse", 42) && bool_is("fals", 42) && bool_is("rue", 42));
    for (pos = 0; pos < 9; pos++) {
        int errors = 0;
        for (i = 1; i < 256; i++) {
            char text[6];
            strcpy(text, pos < 4 ? "true" : "false");
            if ((char)i != text[pos < 4 ? pos : pos - 4]) {
                text[pos < 4 ? pos : pos - 4] = (char)i;
                errors += !bool_is(text, 42);
            }
        }
        CHECK(!errors);
    }

    /* Comparison */
    CHECK(tfsjson_equal(make("abc"), "abc") && tfsjson_equal(make(""), "") && !tfsjson_equal(make("abc"), "ab") && !tfsjson_equal(make("ab"), "abc") && !tfsjson_equal(make("abc"), "abd") && !tfsjson_equal(make(""), "a") && !tfsjson_equal(make("a"), ""));
    a = make("a\0b");
    a.len = 3;
    CHECK(!tfsjson_equal(a, "a") && tfsjson_equal(a, "a") == 0);
    a.buf = NULL;
    a.len = 0;
    CHECK(!tfsjson_equal(a, "") && !tfsjson_equal(a, "a"));

    /* Decoded content */
    CHECK(!start("[\"1\\u003C2\",\"1\\u0032\"]") && !tfsjson_next(&p, &n) && !tfsjson_enter(&p) && !tfsjson_next(&p, &n) && !tfsjson_value(&p, &a));
    CHECK(tfsjson_equal(a, "1<2") && !tfsjson_equal(a, "1<") && !tfsjson_equal(a, "1<23") && !tfsjson_equal(a, "1>2") && !tfsjson_equal(a, "") && !tfsjson_equal(a, a.buf));
    for (pos = 0; pos <= 5; pos++) {
        char buf[6];
        memset(buf, '#', sizeof(buf));
        CHECK(tfsjson_decode_buffer(pos ? buf : NULL, pos, &a) == 3);
        if (pos) {
            const unsigned len = pos > 3 ? 3 : pos - 1;
            CHECK(!memcmp(buf, "1<2", len) && !buf[len] && buf[len + 1] == '#');
        }
    }
    CHECK(!tfsjson_next(&p, &n) && !tfsjson_value(&p, &a));
    CHECK(!tfsjson_to_int64(&a, &i64) && i64 == 12 && !tfsjson_to_uint64(&a, &u64) && u64 == 12 && !tfsjson_to_double(&a, &d) && d == 12);
    {
        /* Any count of whitespaces around a content with escape sequences, 64 characters without them */
        static const char* const contents[] = { "\\u0031", "0000000000000000000000000000000000000000000000000000000000000\\u003001", "tru\\u0065", "0000000000000000000000000000000000000000000000000000000000000\\u0030001", "1\\u00201", "1 \\u0031", "\\u0031\\t1" };
        static const char* const spaces[] = { "\\u0020", "\\n", "\\t\\r", " " };
        unsigned content, space;
        trace t;
        trace_init(&t);
        for (content = 0; content < sizeof(contents) / sizeof(*contents); content++) {
            for (space = 0; space < sizeof(spaces) / sizeof(*spaces); space++) {
                const int is_number = content < 2, is_boolean = content == 2;
                t.len = 0;
                trace_puts(&t, "[\"");
                for (i = 0; i < 100; i++) {
                    trace_puts(&t, spaces[space]);
                }
                trace_puts(&t, contents[content]);
                for (i = 0; i < 100; i++) {
                    trace_puts(&t, spaces[space]);
                }
                trace_puts(&t, "\"]");
                CHECK(!start(t.buf) && !tfsjson_next(&p, &n) && !tfsjson_enter(&p) && !tfsjson_next(&p, &n) && !tfsjson_value(&p, &a));
                i64 = is_number ? 42 : 1;
                u64 = is_number ? 42 : 1;
                d = is_number ? 42 : 1;
                i = is_boolean ? 42 : 1;
                CHECK(tfsjson_to_int64(&a, &i64) == (is_number ? 0 : -1) && i64 == 1 && tfsjson_to_uint64(&a, &u64) == (is_number ? 0 : -1) && u64 == 1);
                CHECK(tfsjson_to_double(&a, &d) == (is_number ? 0 : -1) && d == 1 && tfsjson_to_bool(&a, &i) == (is_boolean ? 0 : -1) && i == 1);
            }
        }
        trace_free(&t);
    }
}

/** -------------------------------------------------------------------------
        More data, end of the data
------------------------------------------------------------------------- **/

static void test_finish(void) {
    /* Whole content, the end of the root number is known */
    CHECK(!start("12") && next_is(NULL, TFSJSON_NUMBER) && tfsjson_value(&p, &v) == TFSJSON_MORE && tfsjson_finish(&p) == TFSJSON_MORE);
    CHECK(value_is("12", TFSJSON_NUMBER) && tfsjson_finish(&p) == TFSJSON_OK && end_is(NULL) && !p.len && tfsjson_finish(&p) == TFSJSON_OK);
    CHECK(!start("12") && tfsjson_finish(&p) && next_is(NULL, TFSJSON_NUMBER) && end_is(NULL) && !tfsjson_finish(&p)); /* Skipped */
    CHECK(!start("[1] {} \n") && tfsjson_finish(&p) && next_is(NULL, TFSJSON_ARRAY) && next_is(NULL, TFSJSON_OBJECT) && tfsjson_finish(&p) && end_is(NULL) && !tfsjson_finish(&p));

    /* Truncated or malformed content */
    CHECK(!start("[1") && tfsjson_finish(&p) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_NUMBER));
    CHECK(value_is("1", TFSJSON_NUMBER) && tfsjson_next(&p, &n) == TFSJSON_MORE && tfsjson_leave(&p) == TFSJSON_MORE && tfsjson_finish(&p));
    CHECK(!start("tru") && tfsjson_finish(&p) && next_is(NULL, TFSJSON_BOOLEAN) && tfsjson_value(&p, &v) == TFSJSON_MORE && tfsjson_next(&p, &n) == TFSJSON_MORE);
    CHECK(!start("1 a") && tfsjson_finish(&p) && next_is(NULL, TFSJSON_NUMBER) && end_is(NULL) && tfsjson_finish(&p));

    /* More data */
    CHECK(!start("[1") && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_NUMBER) && tfsjson_value(&p, &v) == TFSJSON_MORE);
    CHECK(tfsjson_feed(&p, "", 0) == -1 && !tfsjson_feed(&p, "12]", 3) && value_is("12", TFSJSON_NUMBER) && end_is("]") && !tfsjson_finish(&p));
    CHECK(!tfsjson_feed(&p, "2", 1) && next_is(NULL, TFSJSON_NUMBER) && tfsjson_value(&p, &v) == TFSJSON_MORE);

    /* Name and value having escape sequences */
    CHECK(!start("{\"\\u0061\":\"\\n\",\"\":1,2}") && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p));
    CHECK(!tfsjson_next(&p, &n) && tfsjson_equal(n, "a") && !tfsjson_value(&p, &v) && tfsjson_equal(v, "\n"));
    CHECK(!tfsjson_next(&p, &n) && tfsjson_equal(n, ""));
    CHECK(!tfsjson_next(&p, &n) && !tfsjson_equal(n, "")); /* No name */
}

/** -------------------------------------------------------------------------
        Long contents, their code depends on the processor
------------------------------------------------------------------------- **/

static void test_long_contents(void) {
    static char json[500], expected[400], decoded[400];
    static const char* const items[5] = { "", "[]{}", "\\n", "\\\"", "\\\\" };
    static const char* const results[5] = { "", "[]{}", "\n", "\"", "\\" };
    unsigned kind, size, i, errors = 0;
    for (kind = 0; kind < 5; kind++) {
        const unsigned len = (unsigned)strlen(items[kind]);
        const unsigned result_len = (unsigned)strlen(results[kind]);
        for (size = 0; size < 200; size++) {
            for (i = 0; i <= 2 * size + 1; i++) {
                const unsigned place = i / 2; /* Of the item */
                const int is_last = i & 1; /* Else there is a string after the number */
                char* q = json;
                memcpy(q, "[[\"", 3);
                q += 3;
                memset(q, 'x', place);
                memcpy(q + place, items[kind], len);
                memset(q + place + len, 'x', size - place);
                q += size + len;
                memcpy(q, "\"],7,\"\\n", 8);
                q += is_last ? 4 : 8;
                if (!is_last) {
                    memset(q, 'x', 70);
                    q += 70;
                    *q++ = '"';
                }
                *q++ = ']';
                memset(expected, 'x', place);
                memcpy(expected + place, results[kind], result_len);
                memset(expected + place + result_len, 'x', size - place);
                expected[size + result_len] = '\0';

                /* Read, then skipped */
                if (tfsjson_init(&p, json, (unsigned)(q - json), 0) || tfsjson_next(&p, &n) || tfsjson_enter(&p) || tfsjson_next(&p, &n) || tfsjson_enter(&p)
                    || tfsjson_next(&p, &n) || tfsjson_value(&p, &v) || !(v.flags & TFSJSON_ENCODED) != (kind < 2)
                    || tfsjson_decode_buffer(decoded, v.len + 1, &v) != size + result_len || strcmp(decoded, expected) || !end_is("]") || !next_is(NULL, TFSJSON_NUMBER)) {
                    errors++;
                }
                if (tfsjson_init(&p, json, (unsigned)(q - json), 0) || tfsjson_next(&p, &n) || tfsjson_enter(&p) || tfsjson_next(&p, &n)
                    || !next_is(NULL, TFSJSON_NUMBER) || !value_is("7", TFSJSON_NUMBER) || (!is_last && !next_is(NULL, TFSJSON_STRING)) || !end_is("]")) {
                    errors++;
                }
            }
        }
    }
    CHECK(!errors);
}

/* Any number of escape sequences, any length, end at any place (even in an escape sequence). The buffers have the exact size, so an access outside of them is
 * detected by the sanitizers */
static void test_escapes(void) {
    static const char* const items[][2] = { { "\\n", "\n" }, { "\\\"", "\"" }, { "\\\\", "\\" }, { "\\u00e9", "\xC3\xA9" }, { "\\uD83D\\uDE00", "\xF0\x9F\x98\x80" } };
    trace json, expected, decoded;
    unsigned long seed = 1;
    unsigned i, errors = 0;
    trace_init(&json);
    trace_init(&expected);
    trace_init(&decoded);
    for (i = 0; i < 4000; i++) {
        const unsigned size = i / 8 % 200;
        unsigned j, count = 0;
        char* content;
        json.len = expected.len = 0;
        trace_puts(&json, "[\"");
        for (j = 0; j < size; j++) {
            seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF;
            if ((seed >> 16) % (2u << (i & 7))) {
                char letter[2];
                letter[0] = (char)('a' + j % 23); /* So the blocks are not the same ones */
                letter[1] = '\0';
                trace_puts(&json, letter);
                trace_puts(&expected, letter);
            }
            else {
                const char* const* const item = items[(seed >> 24) % 5];
                trace_puts(&json, item[0]);
                trace_puts(&expected, item[1]);
                count++;
            }
        }
        trace_puts(&json, "\",\"\\t\"]");
        content = (char*)malloc(json.len);
        if (!content) {
            errors++;
            break;
        }
        memcpy(content, json.buf, json.len);
        if (tfsjson_init(&p, content, json.len, 0) || tfsjson_next(&p, &n) || tfsjson_enter(&p) || tfsjson_next(&p, &n) || tfsjson_value(&p, &v)
            || v.len != json.len - 9 || !(v.flags & TFSJSON_ENCODED) != !count) {
            errors++;
            v.len = 0;
        }
        for (j = 0; j <= v.len; j++) {
            tfsjson_string part = v;
            unsigned room;
            part.len = j;
            decoded.len = 0;
            tfsjson_decode(&decoded, &part, decode_append);
            for (room = 1; room <= 64; room += room == 1 ? 62 : 1) { /* The code is not the same from 64 */
                char* const buf = (char*)malloc(j + room);
                errors += !buf || tfsjson_decode_buffer(buf, j + room, &part) != decoded.len || memcmp(buf, decoded.len ? decoded.buf : "", decoded.len) || buf[decoded.len];
                free(buf);
            }
        }
        errors += decoded.len != expected.len || (expected.len && memcmp(decoded.buf, expected.buf, expected.len));
        errors += !next_is(NULL, TFSJSON_STRING) || tfsjson_value(&p, &v) || !tfsjson_equal(v, "\t") || !end_is("]");
        free(content);
    }
    CHECK(!errors);
    trace_free(&json);
    trace_free(&expected);
    trace_free(&decoded);
}

/* 3 members in an array, with these whitespaces, name, separator and value, and what follows: the usual cases are read by blocks if there is enough content. The buffer has
 * the exact size, so a read outside of it is detected by the sanitizers */
static int lengths_are_right(const char* line, const char* space, unsigned spaces, unsigned name, const char* colon, const char* value, unsigned value_len, unsigned tail) {
    const unsigned line_len = (unsigned)strlen(line), space_len = (unsigned)strlen(space), indentation = line_len + spaces * space_len, colon_len = (unsigned)strlen(colon);
    const int is_string = *value == '"';
    const unsigned size = 2 + 3 * (indentation + name + 3 + colon_len + value_len) + 2 * indentation + 1 + tail;
    char* const json = (char*)malloc(size);
    char* q = json;
    const char* places[4];
    unsigned i, j;
    int ok;
    if (!json) {
        return 0;
    }
    *q++ = '[';
    *q++ = '{';
    for (j = 0; j < 5; j++) {
        memcpy(q, line, line_len);
        q += line_len;
        for (i = 0; i < spaces; i++) {
            memcpy(q, space, space_len);
            q += space_len;
        }
        if (j < 3) {
            places[j] = q + 1;
            *q++ = '"';
            for (i = 0; i < name; i++) {
                *q++ = i & 1 ? '1' : ':'; /* So the start of a name looks like what follows a name */
            }
            *q++ = '"';
            memcpy(q, colon, colon_len);
            q += colon_len;
            memcpy(q, value, value_len);
            q += value_len;
            *q++ = j < 2 ? ',' : ' ';
        }
        else if (j == 3) {
            places[3] = q;
            *q++ = '}';
        }
    }
    memset(q, ' ', tail);

    ok = q + tail == json + size && !tfsjson_init(&p, json, size, 0) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p);
    for (j = 0; j < 3; j++) {
        const char* const start_of_value = places[j] + name + 1 + colon_len;
        ok = ok && !tfsjson_next(&p, &n) && tfsjson_type(&n) == (is_string ? TFSJSON_STRING : TFSJSON_NUMBER) && n.buf == places[j] && n.len == name;
        if ((tail + j) & 3) { /* Else the value is skipped */
            ok = ok && !tfsjson_value(&p, &v) && v.buf == start_of_value + is_string && v.len == value_len - 2 * (unsigned)is_string && p.buf == start_of_value + value_len
                && !(v.flags & TFSJSON_ENCODED);
        }
    }
    ok = ok && tfsjson_next(&p, &n) == -1 && n.buf == places[3] && n.len == 1 && p.buf == places[3] + 1 && p.buf + p.len == json + size
        && tfsjson_next(&p, &n) == TFSJSON_MORE;
    free(json);
    return ok;
}

static void test_lengths(void) {
    static const char* const lines[][2] = { { "\n", " " }, { "\n", "\t" }, { "\r\n", " " }, { "", " " }, { "\n\n", " " }, { "\t\n ", "\n" } };
    static const char* const colons[] = { ":", ": ", " : ", " :", "  :  ", "\n:\n" };
    char value[90];
    unsigned len, tail, kind, errors = 0;
    for (len = 0; len < 80; len++) {
        for (tail = 0; tail < 80; tail++) {
            for (kind = 0; kind < sizeof(lines) / sizeof(lines[0]); kind++) {
                errors += !lengths_are_right(lines[kind][0], lines[kind][1], len, 3, ": ", "12", 2, tail);
            }
            for (kind = 0; kind < sizeof(colons) / sizeof(colons[0]); kind++) {
                errors += !lengths_are_right("", "", 0, len, colons[kind], "\"v\"", 3, tail);
                errors += !lengths_are_right("\n", " ", 4, len, colons[kind], "\"v\"", 3, tail);
            }
            memset(value, 'v', len + 2);
            value[0] = value[len + 1] = '"';
            errors += !lengths_are_right("", "", 0, 4, ": ", value, len + 2, tail);
            memset(value, '1', len + 1);
            errors += !lengths_are_right("", "", 0, 4, ": ", value, len + 1, tail);
            if (len > 1) {
                value[0] = '-';
                value[1 + (tail & 15) % (len - 1) + (len > 2)] = '.';
                errors += !lengths_are_right("", "", 0, 4, ": ", value, len + 1, tail);
            }
        }
    }
    CHECK(!errors);
}

/* Levels without element, or with a comma after the last one, with these whitespaces before the closing bracket and this count of bytes after */
static void test_empty_levels(void) {
    static const char* const lines[] = { "", "\n", "\r\n", "\n\n", "\n\t" };
    static const char* const levels[] = { "{", "[", "{\"a\":1,", "[1," };
    unsigned line, level, spaces, tail, errors = 0;
    for (line = 0; line < sizeof(lines) / sizeof(lines[0]); line++) {
        for (level = 0; level < sizeof(levels) / sizeof(levels[0]); level++) {
            for (spaces = 0; spaces < 80; spaces++) {
                for (tail = 0; tail < 80; tail++) {
                    const unsigned line_len = (unsigned)strlen(lines[line]), level_len = (unsigned)strlen(levels[level]), end = 1 + level_len + line_len + spaces, size = end + 2 + tail;
                    char* const json = (char*)malloc(size);
                    int ok;
                    if (!json) {
                        errors++;
                        break;
                    }
                    memset(json, ' ', size);
                    json[0] = '[';
                    memcpy(json + 1, levels[level], level_len);
                    memcpy(json + 1 + level_len, lines[line], line_len);
                    json[end] = (char)(*levels[level] + 2);
                    json[end + 1] = ']';
                    ok = !tfsjson_init(&p, json, size, 0) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p)
                        && next_is(NULL, level & 1 ? TFSJSON_ARRAY : TFSJSON_OBJECT) && !tfsjson_enter(&p)
                        && (level < 2 || (next_is(level & 1 ? NULL : "a", TFSJSON_NUMBER) && value_is("1", TFSJSON_NUMBER)))
                        && tfsjson_next(&p, &n) == TFSJSON_END && n.buf == json + end && n.len == 1 && p.buf == json + end + 1
                        && tfsjson_next(&p, &n) == TFSJSON_END && n.buf == json + end + 1 && p.buf == json + end + 2;
                    errors += !ok;
                    free(json);
                }
            }
        }
    }
    CHECK(!errors);
}

/* This content is read by 2 parsers: one has all of it, the other one has only the first bytes, in a buffer with the exact size (so a read outside of it is
 * detected by the sanitizers), and gets more bytes when it needs them. The results must be the same: the codes for the most usual cases are used only if
 * enough bytes are available
 * skipped: what is done with each element (except the root), bit x is for the elements x, x + 4, x + 8...: 0: value, or enter if it is an object or an array,
 * 1: nothing, the next call skips it */
static int is_same_by_parts(const char* json, unsigned size, unsigned first, unsigned more, unsigned skipped) {
    char* const buffer = (char*)malloc(first);
    const char* begin = buffer; /* Place of the start of the content for the second parser */
    tfsjson_parser p2;
    tfsjson_string n2;
    unsigned given = first, count = 0, elements = 0;
    int step = -1, level = 0, ok = buffer ? 1 : 0; /* step: -1: init, 0: next, 1: value, 2: enter */
    memset(&n2, 0, sizeof(n2));
    if (buffer) {
        memcpy(buffer, json, first);
    }
    while (ok) {
        int result = step < 0 ? tfsjson_init(&p, json, size, 0) : (!step ? tfsjson_next(&p, &n) : (step == 1 ? tfsjson_value(&p, &n) : tfsjson_enter(&p))), result2;
        for (;;) {
            unsigned place;
            result2 = step < 0 ? tfsjson_init(&p2, begin, given, 0) : (!step ? tfsjson_next(&p2, &n2) : (step == 1 ? tfsjson_value(&p2, &n2) : tfsjson_enter(&p2)));
            if (result2 != TFSJSON_MORE || given == size) {
                break;
            }
            place = step < 0 ? 0 : (unsigned)(p2.buf - begin);
            given = more < size - given ? given + more : size;
            begin = json;
            if (step >= 0) {
                tfsjson_feed(&p2, json + place, given - place);
            }
        }
        ok = result == result2 && count++ < 2 * size + 10;
        if (result == TFSJSON_MORE || (step < 0 && result)) {
            break;
        }
        ok = ok && p.buf - json == p2.buf - begin;
        if (!step) {
            const tfsjson_type_t type = tfsjson_type(&n);
            ok = ok && !n.buf == !n2.buf && (!n.buf || n.buf - json == n2.buf - begin) && n.len == n2.len && type == tfsjson_type(&n2);
            if (result && !level--) {
                break;
            }
            if (!result && (!level || !(skipped >> (elements++ & 3) & 1))) {
                step = type == TFSJSON_OBJECT || type == TFSJSON_ARRAY ? 2 : 1;
            }
        }
        else {
            if (step == 1 && !result) {
                ok = ok && n.buf - json == n2.buf - begin && n.len == n2.len && tfsjson_type(&n) == tfsjson_type(&n2) && !((n.flags ^ n2.flags) & TFSJSON_ENCODED);
            }
            level += step == 2 && !result;
            step = 0;
        }
    }
    free(buffer);
    return ok;
}

/* All the contents, valid or not, with one of these starts then 4 of these parts */
static void test_all_short_contents(void) {
    static const char* const starts[] = { "", "{", "[", "[{", "{\"a\":1", "{\"a\":", "{\"a\" ", "[1", "[\"String which is not short\"" };
    static const char* const parts[] = { "{", "}", "[", "]", ",", ":", "\"b\"", "2", " ", "\n", "x", "\x01" };
    const unsigned count = sizeof(parts) / sizeof(parts[0]);
    unsigned start_index, i, errors = 0;
    for (start_index = 0; start_index < sizeof(starts) / sizeof(starts[0]); start_index++) {
        for (i = 0; i < count * count * count * count; i++) {
            char json[120];
            unsigned len, j, x = i;
            strcpy(json, starts[start_index]);
            for (j = 0; j < 4; j++, x /= count) {
                strcat(json, parts[x % count]);
            }
            len = (unsigned)strlen(json);
            memset(json + len, ' ', 80); /* So the codes for the most usual cases are used */
            errors += !is_same_by_parts(json, len + 80, 1, 1, 0);
            errors += !is_same_by_parts(json, len + 80, 1, 1, 1 + i % 15);
        }
    }
    CHECK(!errors);
}

/* Content cut at each place */
static void test_truncated(void) {
    static const char* const contents[] = {
        "[{_\"name\": \"value\",_\"n\" : [_],_\"o\": {_},_\"p\": [_1,_\"abcdefghijklmnopqrstuvwxyz\",_],_}_]",
        "{_\"abcdefghijklmnopqrstuvwxyz\":_{_\"a\":_true_}_,_\"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz\":_12.5_}",
        "[_\"String which is not short\",_\"short\",_\"String which is not \\\"short\\\"\",_\"\",_[_\"String which is not short\"_],_1,_\"short\"_,_\"String which is not short\",_{_},_\"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz\",_\"String which is not short\",_\"s\"_]"
    };
    static const char* const lines[] = { "", "\n", "\r\n" };
    unsigned content, line, spaces, first, i, errors = 0;
    for (content = 0; content < sizeof(contents) / sizeof(contents[0]); content++) {
        for (line = 0; line < sizeof(lines) / sizeof(lines[0]); line++) {
            for (spaces = 0; spaces < 48; spaces++) {
                char json[2000];
                unsigned size = 0;
                for (i = 0; contents[content][i]; i++) {
                    if (contents[content][i] == '_') {
                        size += (unsigned)sprintf(json + size, "%s%*s", lines[line], (int)spaces, "");
                    }
                    else {
                        json[size++] = contents[content][i];
                    }
                }
                for (first = 1; first <= size; first++) {
                    const unsigned turn = first + spaces;
                    errors += !is_same_by_parts(json, size, first, size, turn & 1 ? turn >> 1 & 15 : 0);
                }
            }
        }
    }
    CHECK(!errors);
}

/* Same as the C library */
static int is_same_as_libc(const tfsjson_string* s, const char* number, unsigned count) {
    const double expected = strtod(number, NULL);
    double d;
    if (tfsjson_to_double(s, &d)) {
        return 0;
    }
#ifdef TFSJSON_NO_LIBC
    if (count > 15 && d / expected > 1 - 1e-15 && d / expected < 1 + 1e-15) {
        return 1; /* The last digits may be different */
    }
#else
    (void)count;
#endif
    return d == expected;
}

/* Numbers with all counts of digits and all places of the decimal separator, some of them are more than 2^63 or 2^64 */
static void test_digits(void) {
    static const char* const digits[] = { "9071992547409931046273", "9999999999999999999999", "1844674407370955161912" };
    unsigned kind, count, dot, negative, tail, errors = 0;
    for (kind = 0; kind < sizeof(digits) / sizeof(digits[0]); kind++) {
        for (count = 1; count <= 22; count++) {
            for (dot = 0; dot < count; dot++) { /* 0: no decimal separator */
                for (negative = 0; negative < 2; negative++) {
                    for (tail = 0; tail < 40; tail++) {
                        char json[80], number[30];
                        char* q = number;
                        unsigned len;
                        tfsjson_int64 i;
                        if (negative) {
                            *q++ = '-';
                        }
                        memcpy(q, digits[kind], count);
                        if (dot) {
                            memmove(q + dot + 1, q + dot, count - dot);
                            q[dot] = '.';
                            q++;
                        }
                        q[count] = '\0';
                        len = (unsigned)strlen(number);
                        json[0] = '[';
                        memcpy(json + 1, number, len);
                        json[len + 1] = ']';
                        memset(json + len + 2, '7', tail);
                        if (tfsjson_init(&p, json, len + 2 + tail, 0) || tfsjson_next(&p, &n) || tfsjson_enter(&p) || tfsjson_next(&p, &n)
                            || !value_is(number, TFSJSON_NUMBER) || !is_same_as_libc(&v, number, count)) {
                            errors++;
                            continue;
                        }
                        if (count <= 18 && !dot && (tfsjson_to_int64(&v, &i) || (double)i != strtod(number, NULL))) {
                            errors++;
                        }
                        /* The caller may keep only the first characters */
                        while (!tail && --v.len > negative) {
                            number[v.len] = '\0';
                            errors += !is_same_as_libc(&v, number, (unsigned)v.len);
                        }
                    }
                }
            }
        }
    }
    CHECK(!errors);
}

/** -------------------------------------------------------------------------
        Contents of more than 4 GiB
------------------------------------------------------------------------- **/

/* begin, NUL characters, end: this memory is usually not really used, because it is only read. Return the count of NUL characters */
static size_t big_content(char* buf, size_t size, const char* begin, const char* end) {
    const size_t begin_len = strlen(begin), end_len = strlen(end);
    memset(buf, 0, 100);
    memset(buf + size - 100, 0, 100);
    memcpy(buf, begin, begin_len);
    memcpy(buf + size - end_len, end, end_len);
    return size - begin_len - end_len;
}

/* In chunks of 1 MiB, also with a 32-bit program: what is not read is skipped, and the parts not yet consumed are always short. Return the count of failures */
int test_json_big_chunks(void) {
    static const char* const contents[][2] = { { "[\"", "\",1]" }, { "[[\"", "\"],1]" }, { "[{\"", "\":2},1]" } };
    const size_t size = (size_t)1 << 20;
    char* const buf = (char*)malloc(size);
    unsigned content;
    failures = 0;
    CHECK(buf);
    for (content = 0; buf && content < sizeof(contents) / sizeof(contents[0]); content++) {
        const char* const end = contents[content][1];
        unsigned chunks = 0;
        int result;
        memset(buf, 'x', size);
        CHECK(!tfsjson_init(&p, contents[content][0], strlen(contents[content][0]), 0) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && !tfsjson_next(&p, &n));
        while ((result = tfsjson_next(&p, &n)) == TFSJSON_MORE && p.len < 100 && ++chunks <= 4097) {
            memset(buf, 'x', 100);
            memcpy(buf, p.buf, p.len);
            if (chunks == 4097) {
                memcpy(buf + size - strlen(end), end, strlen(end));
            }
            CHECK(!tfsjson_feed(&p, buf, size));
        }
        CHECK(chunks == 4097 && !result && tfsjson_type(&n) == TFSJSON_NUMBER && value_is("1", TFSJSON_NUMBER) && end_is("]"));
    }
    free(buf);
    return failures;
}

/* Length of the last part, it is the one of the content only if this content is provided at once */
static void big_append(void* s, const char* buf, size_t len) {
    (void)buf;
    *(size_t*)s = len;
}

/* Return the count of failures, -1 if it is not possible (32-bit program or not enough memory) */
int test_json_big(void) {
    const size_t size = ((size_t)1 << 16 << 16) + 1000; /* 1000 in a 32-bit program */
    char* const buf = size > 1000 ? (char*)calloc(size, 1) : NULL;
    char small[8];
    int value = 42;
    size_t len, decoded = 0;
    if (!buf) {
        return -1;
    }
    failures = 0;

    /* Name, the data is cut at its start, then just before its end, then just after */
    len = big_content(buf, size, "{\"", "\":true}");
    CHECK(!tfsjson_init(&p, buf, 200, 0) && next_is(NULL, TFSJSON_OBJECT) && !tfsjson_enter(&p) && tfsjson_next(&p, &n) == TFSJSON_MORE);
    CHECK(!tfsjson_feed(&p, p.buf, (size_t)(buf + size - 7 - p.buf)) && tfsjson_next(&p, &n) == TFSJSON_MORE);
    CHECK(!tfsjson_feed(&p, p.buf, (size_t)(buf + size - 6 - p.buf)) && tfsjson_next(&p, &n) == TFSJSON_MORE);
    CHECK(!tfsjson_feed(&p, p.buf, (size_t)(buf + size - p.buf)) && !tfsjson_next(&p, &n) && n.buf == buf + 2 && n.len == len);
    CHECK(value_is("true", TFSJSON_BOOLEAN) && end_is("}"));

    /* String */
    len = big_content(buf, size, "[\"", "\\n\",1]");
    CHECK(!tfsjson_init(&p, buf, size, 0) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_STRING));
    CHECK(!tfsjson_value(&p, &v) && v.buf == buf + 2 && v.len == len + 2 && next_is(NULL, TFSJSON_NUMBER));
    CHECK((v.flags & TFSJSON_ENCODED) && tfsjson_decode_buffer(small, sizeof(small), &v) == len + 1 && !small[7]);
    v.flags &= ~TFSJSON_ENCODED;
    tfsjson_decode(&decoded, &v, big_append);
    CHECK(decoded == len + 2);

    /* Skipped array */
    big_content(buf, size, "[[\"", "\"],1]");
    CHECK(!tfsjson_init(&p, buf, size, 0) && next_is(NULL, TFSJSON_ARRAY) && !tfsjson_enter(&p) && next_is(NULL, TFSJSON_ARRAY));
    CHECK(next_is(NULL, TFSJSON_NUMBER) && value_is("1", TFSJSON_NUMBER) && end_is("]"));

    /* The length has the same low bits as the one of "true" */
    big_content(buf, size, "true", "");
    v.buf = buf;
    v.len = size - 1000 + 4;
    v.flags = 0;
    CHECK(tfsjson_to_bool(&v, &value) == -1 && value == 42);

    free(buf);
    return failures;
}

int test_json_api(void) {
    failures = 0;
    test_init();
    test_strings();
    test_decode();
    test_sequences();
    test_types();
    test_long_string();
    test_long_names();
    test_after_malformed();
    test_depth();
    test_conversions();
    test_finish();
    test_long_contents();
    test_escapes();
    test_lengths();
    test_empty_levels();
    test_all_short_contents();
    test_truncated();
    test_digits();
    return failures;
}

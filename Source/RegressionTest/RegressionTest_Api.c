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
 * Unit tests of the functions not covered by the traces of XML files
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest.h"
#include "tfsxml/tfsxml.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(COND) check_result((COND) ? 1 : 0, #COND, __LINE__)

static void check_result(int ok, const char* text, int line) {
    if (!ok) {
        printf("FAILED: %s (RegressionTest_Api.c:%d)\n", text, line);
        fflush(stdout);
        failures++;
    }
}

static tfsxml_string make(const char* s) {
    tfsxml_string r;
    r.buf = s;
    r.len = strlen(s);
    r.flags = 0;
    return r;
}

static int sign(int value) {
    return value < 0 ? -1 : (value > 0 ? 1 : 0);
}

/** -------------------------------------------------------------------------
        tfsxml_init
------------------------------------------------------------------------- **/

static int init_offset(const char* buf, unsigned len) {
    tfsxml_parser p;
    memset(&p, 0, sizeof(p));
    switch (tfsxml_init(&p, buf, len, 0)) {
        case 0:  break;
        case 1:  return -3; /* More data is needed */
        default: return -1;
    }
    if (p.buf + p.len != buf + len) {
        return -2; /* The parser must see the whole buffer */
    }
    return (int)(p.buf - buf);
}

static void test_init(void) {
    tfsxml_parser p;
    tfsxml_string n;
    CHECK(tfsxml_init(&p, "<a/>", 4, 1) == -1);
    CHECK(init_offset("", 0) == -3);
    CHECK(init_offset("a", 1) == -1);
    CHECK(init_offset(" a<b/>", 6) == -1);
    CHECK(init_offset("<", 1) == 0);
    CHECK(init_offset("<a/>", 4) == 0);
    CHECK(init_offset(" \t\r\n<a/>", 8) == 4);
    CHECK(init_offset("\xEF\xBB\xBF<a/>", 7) == 3);
    CHECK(init_offset("\xEF\xBB\xBF \n<a/>", 9) == 5);
    CHECK(init_offset("\xEF\xBB\xBF", 3) == -3);
    CHECK(init_offset("\xEF\xBB", 2) == -3);
    CHECK(init_offset(" \n", 2) == -3);
    CHECK(init_offset("\xEF\xBB\xBF\n", 4) == -3);
    CHECK(init_offset("\xEF<", 2) == -1);
    CHECK(init_offset("\xEF\xBB\xBF\xEF\xBB\xBF<a/>", 10) == -1);
    CHECK(init_offset("\xFF\xFE<\0a\0/\0>\0", 10) == -1);
    CHECK(init_offset("\xFE\xFF\0<\0a\0/\0>", 10) == -1);

    /* Refused content, the next functions can be called */
    memset(&p, 0xFF, sizeof(p));
    CHECK(tfsxml_init(&p, "a", 1, 0) == -1 && tfsxml_finish(&p) == 1 && tfsxml_next(&p, &n) == -1);
    memset(&p, 0xFF, sizeof(p));
    CHECK(tfsxml_init(&p, " ", 1, 0) == 1 && tfsxml_finish(&p) == 0 && tfsxml_next(&p, &n) == -1);
}

/** -------------------------------------------------------------------------
        Helpers
------------------------------------------------------------------------- **/

static void test_strcmp(void) {
    CHECK(tfsxml_strcmp_charp(make("abc"), "abc") == 0);
    CHECK(tfsxml_strcmp_charp(make(""), "") == 0);
    CHECK(sign(tfsxml_strcmp_charp(make("abc"), "abd")) == -1);
    CHECK(sign(tfsxml_strcmp_charp(make("abd"), "abc")) == 1);
    CHECK(sign(tfsxml_strcmp_charp(make("ab"), "abc")) == -1);
    CHECK(sign(tfsxml_strcmp_charp(make("abc"), "ab")) == 1);
    CHECK(sign(tfsxml_strcmp_charp(make(""), "a")) == -1);
    CHECK(sign(tfsxml_strcmp_charp(make("a"), "")) == 1);
    CHECK(sign(tfsxml_strcmp_charp(make("\xC3\xA9"), "e")) == 1); /* Same as strcmp, bytes are unsigned */
    CHECK(sign(tfsxml_strcmp_charp(make("e"), "\xC3\xA9")) == -1);
    CHECK(sign(tfsxml_strcmp_charp(make("ab\xC3\xA9"), "ab")) == 1);
    {
        /* Not NUL terminated */
        tfsxml_string a;
        a.buf = "abcdef";
        a.len = 3;
        a.flags = 0;
        CHECK(tfsxml_strcmp_charp(a, "abc") == 0);
        CHECK(sign(tfsxml_strcmp_charp(a, "abcd")) == -1);
        CHECK(sign(tfsxml_strcmp_charp(a, "ab")) == 1);
    }
}

static void test_strncmp(void) {
    CHECK(tfsxml_strncmp_charp(make("abcdef"), "abc", 3) == 0);
    CHECK(tfsxml_strncmp_charp(make("abc"), "abc", 3) == 0);
    CHECK(tfsxml_strncmp_charp(make("abc"), "abc", 10) == 0);
    CHECK(tfsxml_strncmp_charp(make("abc"), "abd", 2) == 0);
    CHECK(tfsxml_strncmp_charp(make("abc"), "abcd", 3) == 0); /* Same as strncmp */
    CHECK(tfsxml_strncmp_charp(make("abc"), "xyz", 0) == 0);
    CHECK(tfsxml_strncmp_charp(make(""), "", 5) == 0);
    CHECK(sign(tfsxml_strncmp_charp(make("abcdef"), "abd", 3)) == -1);
    CHECK(sign(tfsxml_strncmp_charp(make("ab"), "abc", 3)) == -1);
    CHECK(sign(tfsxml_strncmp_charp(make("abc"), "ab", 3)) == 1);
    CHECK(tfsxml_strncmp_charp(make("dc:title"), "dc:", 3) == 0);
    CHECK(tfsxml_strncmp_charp(make("ITU-R_BS.2076-2"), "ITU-R_BS.2076-", 14) == 0);
}

static int strstr_offset(const char* a, const char* b) {
    tfsxml_string s = make(a);
    tfsxml_string r = tfsxml_strstr_charp(s, b);
    if (!r.buf) {
        return r.len ? -2 : -1;
    }
    if (r.buf < s.buf || r.buf + r.len != s.buf + s.len) {
        return -3; /* Must be the end of a */
    }
    return (int)(r.buf - s.buf);
}

static void test_strstr(void) {
    CHECK(strstr_offset("hello world", "world") == 6);
    CHECK(strstr_offset("hello", "ll") == 2);
    CHECK(strstr_offset("hello", "h") == 0);
    CHECK(strstr_offset("hello", "o") == 4);
    CHECK(strstr_offset("hello", "hello") == 0);
    CHECK(strstr_offset("hello", "xyz") == -1);
    CHECK(strstr_offset("hello", "hellos") == -1);
    CHECK(strstr_offset("hello", "lo!") == -1);
    CHECK(strstr_offset("aab", "ab") == 1);
    CHECK(strstr_offset("ababc", "abc") == 2);
    CHECK(strstr_offset("", "a") == -1);
    CHECK(strstr_offset("abc", "") == 0);
    CHECK(strstr_offset("urn:ebu:metadata-schema:ebucore", "ebucore") == 24);
    {
        /* Not NUL terminated */
        tfsxml_string a, r;
        a.buf = "abcdef";
        a.len = 4;
        a.flags = 0;
        r = tfsxml_strstr_charp(a, "ef");
        CHECK(!r.buf && !r.len);
        r = tfsxml_strstr_charp(a, "de");
        CHECK(!r.buf && !r.len);
        r = tfsxml_strstr_charp(a, "cd");
        CHECK(r.buf == a.buf + 2 && r.len == 2);
    }
}

/** -------------------------------------------------------------------------
        Namespaces in names
------------------------------------------------------------------------- **/

/* Position and length of the local name and of the prefix of a, compared to the expected ones (-1 for a NULL prefix) */
static int name_parts(const char* a, int local_pos, int local_len, int prefix_len) {
    tfsxml_string s = make(a);
    tfsxml_string l = tfsxml_local_name(s);
    tfsxml_string p = tfsxml_prefix(s);
    if (l.buf != s.buf + local_pos || l.len != (unsigned)local_len || l.flags != s.flags) {
        return 0;
    }
    if (prefix_len < 0) {
        return !p.buf && !p.len;
    }
    return p.buf == s.buf && p.len == (unsigned)prefix_len && p.flags == s.flags;
}

static void test_names(void) {
    CHECK(name_parts("dc:title", 3, 5, 2));
    CHECK(name_parts("title", 0, 5, -1));
    CHECK(name_parts(":title", 1, 5, 0));   /* Empty prefix */
    CHECK(name_parts("dc:", 3, 0, 2));      /* Empty local name */
    CHECK(name_parts("a:b:c", 4, 1, 3));    /* Last ":" */
    CHECK(name_parts(":", 1, 0, 0));
    CHECK(name_parts("", 0, 0, -1));

    CHECK(tfsxml_strcmp_local_charp(make("dc:title"), "title") == 0);
    CHECK(tfsxml_strcmp_local_charp(make("title"), "title") == 0);
    CHECK(tfsxml_strcmp_local_charp(make("ebucore:title"), "title") == 0);
    CHECK(tfsxml_strcmp_local_charp(make("dc:"), "") == 0);
    CHECK(sign(tfsxml_strcmp_local_charp(make("dc:titles"), "title")) == 1);
    CHECK(sign(tfsxml_strcmp_local_charp(make("dc:tit"), "title")) == -1);
    CHECK(sign(tfsxml_strcmp_local_charp(make("dc:title"), "dc:title")) == 1); /* "title" compared */

    CHECK(tfsxml_strcmp_prefix_charp(make("dc:title"), "dc") == 0);
    CHECK(tfsxml_strcmp_prefix_charp(make("xmlns:dc"), "xmlns") == 0);
    CHECK(tfsxml_strcmp_prefix_charp(make("title"), "") == 0);   /* No prefix */
    CHECK(tfsxml_strcmp_prefix_charp(make(":title"), "") == 0);  /* Empty prefix */
    CHECK(sign(tfsxml_strcmp_prefix_charp(make("title"), "dc")) == -1);
    CHECK(sign(tfsxml_strcmp_prefix_charp(make("dc:title"), "")) == 1);
    CHECK(sign(tfsxml_strcmp_prefix_charp(make("dcx:title"), "dc")) == 1);
    CHECK(sign(tfsxml_strcmp_prefix_charp(make("d:title"), "dc")) == -1);
    CHECK(sign(tfsxml_strcmp_prefix_charp(make("dc:title"), "dc:")) == -1);

    {
        /* Not NUL terminated */
        tfsxml_string a;
        a.buf = "dc:title";
        a.len = 4;
        a.flags = 0;
        CHECK(tfsxml_strcmp_local_charp(a, "t") == 0);
        CHECK(tfsxml_strcmp_prefix_charp(a, "dc") == 0);
        a.len = 2; /* ":" after the end */
        CHECK(tfsxml_strcmp_local_charp(a, "dc") == 0);
        CHECK(tfsxml_strcmp_prefix_charp(a, "") == 0);
        CHECK(!tfsxml_prefix(a).buf);
    }
    {
        /* NULL string (e.g. not found by tfsxml_strstr_charp) */
        tfsxml_string a, r;
        a.buf = NULL;
        a.len = 0;
        a.flags = 0;
        r = tfsxml_local_name(a);
        CHECK(!r.buf && !r.len);
        r = tfsxml_prefix(a);
        CHECK(!r.buf && !r.len);
        CHECK(tfsxml_strcmp_local_charp(a, "") == 0);
        CHECK(tfsxml_strcmp_prefix_charp(a, "") == 0);
        CHECK(sign(tfsxml_strcmp_local_charp(a, "a")) == -1);
    }
    {
        /* Names from the parser */
        static const char xml[] = "<dc:title xml:lang=\"en\" id=\"1\">T</dc:title>";
        tfsxml_parser p;
        tfsxml_string n, v;
        CHECK(!tfsxml_init(&p, xml, (unsigned)(sizeof(xml) - 1), 0));
        CHECK(!tfsxml_next(&p, &n));
        CHECK(!tfsxml_strcmp_local_charp(n, "title") && !tfsxml_strcmp_prefix_charp(n, "dc"));
        CHECK(!tfsxml_attr(&p, &n, &v));
        CHECK(!tfsxml_strcmp_local_charp(n, "lang") && !tfsxml_strcmp_prefix_charp(n, "xml"));
        CHECK(!tfsxml_attr(&p, &n, &v));
        CHECK(!tfsxml_strcmp_local_charp(n, "id") && !tfsxml_strcmp_prefix_charp(n, ""));
        CHECK(tfsxml_attr(&p, &n, &v) == -1);
        CHECK(!tfsxml_enter(&p));
        CHECK(tfsxml_next(&p, &n) == -1);
        CHECK(!tfsxml_strcmp_local_charp(n, "title") && !tfsxml_strcmp_prefix_charp(n, "dc")); /* End tag */
    }
}

/** -------------------------------------------------------------------------
        tfsxml_decode
------------------------------------------------------------------------- **/

static void decode_append(void* s, const char* buf, size_t len) {
    trace_append((trace*)s, buf, len);
}

static void check_decode(const char* raw, size_t raw_len, unsigned flags, const char* expected, size_t expected_len, int line) {
    char* const copy = raw_len ? (char*)malloc(raw_len) : NULL; /* Exact size, so a read outside of it is detected by the sanitizers */
    tfsxml_string v;
    trace out;
    if (copy) {
        memcpy(copy, raw, raw_len);
    }
    v.buf = copy;
    v.len = raw_len;
    v.flags = flags;
    trace_init(&out);
    tfsxml_decode(&out, &v, decode_append);
    free(copy);
    if (out.len != expected_len || (expected_len && memcmp(out.buf, expected, expected_len))) {
        printf("FAILED: decode of \"%s\" gives \"%s\" (RegressionTest_Api.c:%d)\n", raw, out.buf ? out.buf : "", line);
        fflush(stdout);
        failures++;
    }
    trace_free(&out);
}

#define DECODE(RAW, EXPECTED) check_decode(RAW, sizeof(RAW) - 1, TFSXML_ENCODED, EXPECTED, sizeof(EXPECTED) - 1, __LINE__)
#define DECODE_RAW(RAW) check_decode(RAW, sizeof(RAW) - 1, TFSXML_ENCODED, RAW, sizeof(RAW) - 1, __LINE__)

static void test_decode(void) {
    /* Not flagged as encoded */
    check_decode("a&amp;b", 7, 0, "a&amp;b", 7, __LINE__);
    check_decode("", 0, 0, "", 0, __LINE__);
    check_decode("", 0, TFSXML_ENCODED, "", 0, __LINE__);

    /* Predefined entities */
    DECODE("&amp;", "&");
    DECODE("&lt;&gt;&quot;&apos;", "<>\"'");
    DECODE("a&amp;b&lt;c", "a&b<c");
    DECODE("&amp;amp;", "&amp;");
    DECODE("&amp;&amp;", "&&");
    DECODE_RAW("&unknown;");
    DECODE_RAW("&amp");
    DECODE_RAW("&");
    DECODE_RAW("&;");
    DECODE_RAW("&am;");
    DECODE_RAW("&ampx;");
    DECODE_RAW("&AMP;");
    DECODE("&&amp;", "&&");
    DECODE("&a&lt;", "&a<");
    DECODE("&lt&lt;", "&lt<");

    /* Character references */
    DECODE("&#65;", "A");
    DECODE("&#x41;", "A");
    DECODE("&#X41;", "A");
    DECODE("&#x6a;&#x6A;", "jj");
    DECODE("&#0065;", "A");
    DECODE("&#x7F;", "\x7F");
    DECODE("&#x80;", "\xC2\x80");
    DECODE("&#xE9;", "\xC3\xA9");
    DECODE("&#233;", "\xC3\xA9");
    DECODE("&#x7FF;", "\xDF\xBF");
    DECODE("&#x800;", "\xE0\xA0\x80");
    DECODE("&#x20AC;", "\xE2\x82\xAC");
    DECODE("&#xFFFD;", "\xEF\xBF\xBD");
    DECODE("&#x10000;", "\xF0\x90\x80\x80");
    DECODE("&#x1F600;", "\xF0\x9F\x98\x80");
    DECODE("&#x10FFFF;", "\xF4\x8F\xBF\xBF");
    DECODE("&#1114111;", "\xF4\x8F\xBF\xBF");
    DECODE("&#x0000000041;", "A");
    DECODE_RAW("&#x110000;");
    DECODE_RAW("&#1114112;");
    DECODE_RAW("&#x7FFFFFFF;");
    DECODE_RAW("&#99999999999999999999;");
    DECODE_RAW("&#xFFFFFFFFFFFFFFFF41;");
    DECODE_RAW("&#xZZ;");
    DECODE_RAW("&#x4G;");
    DECODE_RAW("&#x4g;");
    DECODE_RAW("&#x4@;");
    DECODE_RAW("&#x4`;");
    DECODE_RAW("&#x4:;");
    DECODE_RAW("&#x4/;");
    DECODE_RAW("&#4:;");
    DECODE_RAW("&#4/;");
    DECODE_RAW("&#12a;");
    DECODE_RAW("&#-1;");
    DECODE_RAW("&#x 41;");
    DECODE_RAW("&#;");
    DECODE_RAW("&#x;");
    DECODE_RAW("&#0;");
    DECODE_RAW("&#x0;");
    DECODE_RAW("&#xD800;");
    DECODE_RAW("&#xDFFF;");
    DECODE("&#xD7FF;", "\xED\x9F\xBF");
    DECODE("&#xE000;", "\xEE\x80\x80");
    DECODE("x&#65;y&#66;z", "xAyBz");

    /* CDATA */
    DECODE("<![CDATA[a<b]]>", "a<b");
    DECODE("x<![CDATA[]]>y", "xy");
    DECODE("<![CDATA[&amp;]]>", "&amp;");
    DECODE("a<![CDATA[b]]>c<![CDATA[d]]>e", "abcde");
    DECODE("<![CDATA[a]]]>", "a]");
    DECODE("<![CDATA[]]]]>", "]]");
    DECODE("<![CDATA[a]]b]]>", "a]]b");
    DECODE("<![CDATA[a]>b]]>", "a]>b");
    DECODE("&lt;<![CDATA[&lt;]]>&lt;", "<&lt;<");
    DECODE("<![CDATA[<![CDATA[x]]>", "<![CDATA[x");
    DECODE_RAW("<![CDATA[ab");
    DECODE_RAW("<![CDATA[");
    DECODE_RAW("<![CDATA[]");
    DECODE_RAW("<![CDATA[]]");
    DECODE_RAW("<![CDATA[a]]");
    DECODE("&amp;<![CDATA[", "&<![CDATA[");
    DECODE_RAW("<![CDATA");
    DECODE_RAW("<![cdata[a]]>");
    DECODE_RAW("a<b");
    DECODE_RAW("<");

    /* Long content without entity end */
    {
        size_t size = 100000;
        char* raw = (char*)malloc(size);
        if (raw) {
            memset(raw, '&', size);
            check_decode(raw, size, TFSXML_ENCODED, raw, size, __LINE__);
            free(raw);
        }
    }
}

/** -------------------------------------------------------------------------
        Call sequences
------------------------------------------------------------------------- **/

static tfsxml_parser seq_p;
static tfsxml_string seq_n, seq_v;

static int start(const char* xml) {
    return tfsxml_init(&seq_p, xml, (unsigned)strlen(xml), 0);
}

static int next_is(const char* name) {
    return !tfsxml_next(&seq_p, &seq_n) && !tfsxml_strcmp_charp(seq_n, name);
}

static int attr_is(const char* name, const char* value) {
    return !tfsxml_attr(&seq_p, &seq_n, &seq_v) && !tfsxml_strcmp_charp(seq_n, name) && !tfsxml_strcmp_charp(seq_v, value);
}

static int value_is(const char* value) {
    return !tfsxml_value(&seq_p, &seq_v) && !tfsxml_strcmp_charp(seq_v, value);
}

static int text_is(const char* value) {
    return !tfsxml_text(&seq_p, &seq_v) && !tfsxml_strcmp_charp(seq_v, value);
}

static int attr_end(void) {
    return tfsxml_attr(&seq_p, &seq_n, &seq_v) == -1;
}

static void test_sequences(void) {
    /* Leave the entered element, its content not yet parsed is skipped */
    CHECK(!start("<r><a x='1'><b/></a><c/></r><z/>"));
    CHECK(next_is("r"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(next_is("a"));
    CHECK(!tfsxml_leave(&seq_p)); /* Attributes of a not read */
    CHECK(next_is("z"));

    CHECK(!start("<r><a x='1'><b/></a><c/></r><z/>"));
    CHECK(next_is("r"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(next_is("a"));
    CHECK(attr_is("x", "1"));
    CHECK(tfsxml_attr(&seq_p, &seq_n, &seq_v) == -1);
    CHECK(!tfsxml_leave(&seq_p)); /* All attributes of a read */
    CHECK(next_is("z"));

    CHECK(!start("<r><a x='1'><b/></a><c/></r><z/>"));
    CHECK(next_is("r"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(next_is("a"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(!tfsxml_leave(&seq_p)); /* Leave a */
    CHECK(next_is("c"));
    CHECK(tfsxml_next(&seq_p, &seq_n) == -1);
    CHECK(next_is("z"));

    CHECK(!start("<r><a/><c/></r><z/>"));
    CHECK(next_is("r"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(next_is("a"));
    CHECK(tfsxml_enter(&seq_p) == -1); /* Empty element */
    CHECK(!tfsxml_leave(&seq_p)); /* Leave r */
    CHECK(next_is("z"));

    /* Leave without entered element, nothing is skipped */
    CHECK(!start("<r><a/></r><z/>"));
    CHECK(tfsxml_leave(&seq_p) == -1);
    CHECK(next_is("r"));
    CHECK(tfsxml_leave(&seq_p) == -1);
    CHECK(!tfsxml_enter(&seq_p)); /* r still can be entered */
    CHECK(next_is("a"));
    CHECK(tfsxml_next(&seq_p, &seq_n) == -1);
    CHECK(tfsxml_leave(&seq_p) == -1); /* r is already left */
    CHECK(next_is("z"));
    CHECK(tfsxml_leave(&seq_p) == -1);

    CHECK(!start("</x><r><a/></r><z/>"));
    CHECK(tfsxml_next(&seq_p, &seq_n) == -1); /* Junk end tag */
    CHECK(tfsxml_leave(&seq_p) == -1);
    CHECK(next_is("r"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(!tfsxml_leave(&seq_p));
    CHECK(tfsxml_leave(&seq_p) == -1);
    CHECK(next_is("z"));

    /* More entered elements than what the parser counts */
    {
        char xml[100 * 7 + 1];
        int i;
        for (i = 0; i < 100; i++) {
            memcpy(xml + i * 3, "<a>", 3);
            memcpy(xml + 300 + i * 4, "</a>", 4);
        }
        xml[700] = '\0';
        CHECK(!start(xml));
        for (i = 0; i < 100; i++) {
            CHECK(next_is("a"));
            CHECK(!tfsxml_enter(&seq_p));
        }
        for (i = 0; i < 100; i++) {
            CHECK(!tfsxml_leave(&seq_p));
        }
        CHECK(!seq_p.len);
    }

    /* Value */
    CHECK(!start("<r><a>x&amp;y<b/>z</a><c>1</c></r>"));
    CHECK(next_is("r"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(next_is("a"));
    CHECK(value_is("x&amp;y"));
    CHECK(seq_v.flags & 1);
    CHECK(tfsxml_enter(&seq_p) == -1); /* Content already parsed */
    CHECK(tfsxml_value(&seq_p, &seq_v) == -1);
    CHECK(next_is("c"));
    CHECK(value_is("1"));
    CHECK(!(seq_v.flags & 1));
    CHECK(tfsxml_next(&seq_p, &seq_n) == -1);
    CHECK(tfsxml_next(&seq_p, &seq_n) == 1);

    /* No CDATA section in attributes, with or without entity */
    CHECK(!tfsxml_init(&seq_p, "<r a=\"<![CDATA[b]]>\" c=\"&amp;<![CDATA[&lt;]]>\"/>", 48, 0));
    CHECK(next_is("r"));
    CHECK(!tfsxml_attr(&seq_p, &seq_n, &seq_v));
    check_decode(seq_v.buf, seq_v.len, (unsigned)seq_v.flags, "<![CDATA[b]]>", 13, __LINE__);
    CHECK(!tfsxml_attr(&seq_p, &seq_n, &seq_v));
    check_decode(seq_v.buf, seq_v.len, (unsigned)seq_v.flags, "&<![CDATA[<]]>", 14, __LINE__);

    /* Value is available before the end of the element, the rest of the element is skipped by the next call */
    {
        static const char xml[] = "<r><a>1<b><c/></b></a><d/></r><z/>";
        const unsigned len = (unsigned)(sizeof(xml) - 1);
        unsigned size;
        int i;
        for (size = 8; size <= len; size++) {
            for (i = 0; i < 3; i++) {
                int result;
                CHECK(!tfsxml_init(&seq_p, xml, size, 0));
                CHECK(next_is("r"));
                CHECK(!tfsxml_enter(&seq_p));
                CHECK(next_is("a"));
                CHECK(value_is("1") || size < 9);
                if (size < 9) {
                    continue; /* Type of the markup after the value is not known */
                }
                CHECK(tfsxml_value(&seq_p, &seq_v) == -1);
                CHECK(tfsxml_enter(&seq_p) == -1);
                if (i == 1 && tfsxml_next(&seq_p, &seq_n) <= 0) {
                    continue; /* Skip not interrupted */
                }
                if (i) {
                    /* Leave r, also if the skip of a by tfsxml_next was interrupted */
                    while ((result = tfsxml_leave(&seq_p)) == 1 && seq_p.buf + seq_p.len != xml + len) {
                        seq_p.len = (unsigned)(xml + len - seq_p.buf);
                    }
                    CHECK(!result);
                    seq_p.len = (unsigned)(xml + len - seq_p.buf);
                    CHECK(next_is("z"));
                }
                else {
                    while ((result = tfsxml_next(&seq_p, &seq_n)) == 1 && seq_p.buf + seq_p.len != xml + len) {
                        seq_p.len = (unsigned)(xml + len - seq_p.buf);
                    }
                    CHECK(!result && !tfsxml_strcmp_charp(seq_n, "d"));
                }
            }
        }
    }

    /* Attributes are available only after next */
    CHECK(!start("<r a='1'><b c='2'/></r>"));
    CHECK(tfsxml_attr(&seq_p, &seq_n, &seq_v) == -1);
    CHECK(next_is("r"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(tfsxml_attr(&seq_p, &seq_n, &seq_v) == -1);
    CHECK(next_is("b"));
    CHECK(attr_is("c", "2"));
    CHECK(tfsxml_attr(&seq_p, &seq_n, &seq_v) == -1);
    CHECK(tfsxml_attr(&seq_p, &seq_n, &seq_v) == -1);

    /* Strings returned by next are not to be decoded, whatever was the previous content */
    CHECK(!start("<r/>"));
    seq_n.flags = 0xFFFF;
    CHECK(next_is("r"));
    CHECK(!(seq_n.flags & TFSXML_ENCODED) && tfsxml_type(&seq_n) == TFSXML_ELEMENT);

    /* Text (mixed content) and end tag names */
    CHECK(!start("<p>One <b>two</b> three<!--c-->four<![CDATA[<5>]]>&amp;six</p >"));
    CHECK(next_is("p"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(text_is("One "));
    CHECK(!(seq_v.flags & 1));
    CHECK(next_is("b"));
    CHECK(text_is(" three")); /* Content of b is skipped */
    CHECK(next_is("!--c--"));
    CHECK(text_is("four<![CDATA[<5>]]>&amp;six"));
    CHECK(seq_v.flags & 1);
    CHECK(tfsxml_text(&seq_p, &seq_v) == -1);
    CHECK(tfsxml_next(&seq_p, &seq_n) == -1 && !tfsxml_strcmp_charp(seq_n, "p"));
    CHECK(tfsxml_text(&seq_p, &seq_v) == 1);
    CHECK(tfsxml_next(&seq_p, &seq_n) == 1);

    CHECK(!start("<r><a>x<c/>y</a>z</r>"));
    CHECK(next_is("r"));
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(tfsxml_text(&seq_p, &seq_v) == -1);
    CHECK(next_is("a"));
    CHECK(attr_end());
    CHECK(!tfsxml_enter(&seq_p));
    CHECK(text_is("x"));
    CHECK(next_is("c"));
    CHECK(text_is("y")); /* After an empty element */
    CHECK(tfsxml_next(&seq_p, &seq_n) == -1 && !tfsxml_strcmp_charp(seq_n, "a"));
    CHECK(text_is("z"));
    CHECK(tfsxml_next(&seq_p, &seq_n) == -1 && !tfsxml_strcmp_charp(seq_n, "r"));

    /* Processing instructions end with "?>" */
    CHECK(!start("<?pi a > b?><r/>"));
    CHECK(next_is("?pi a > b?"));
    CHECK(next_is("r"));

    /* DOCTYPE ends after its internal subset */
    CHECK(!start("<!DOCTYPE a [<!ENTITY b \"]>\"><!-- ']> --><?p ]>?>]><a/>"));
    CHECK(next_is("!DOCTYPE a [<!ENTITY b \"]>\"><!-- ']> --><?p ]>?>]"));
    CHECK(next_is("a"));
    CHECK(!start("<!DOCTYPE a SYSTEM 'b>c'><a/>"));
    CHECK(next_is("!DOCTYPE a SYSTEM 'b>c'"));
    CHECK(!start("<!DOCTYPE a [ ><a/>"));
    CHECK(tfsxml_next(&seq_p, &seq_n) == 1 && seq_p.len == 19);
    CHECK(!start("<!DOCTYP [><a/>")); /* Other declarations end at the first ">" */
    CHECK(next_is("!DOCTYP ["));
}

/* Long items with data byte per byte around the positions used for resuming, and other function called when data is missing */
static void test_long_items(void) {
    static const char* const contents[][3] = {
        { "<r>",                 "a",         "</r>" },
        { "<r>&amp;",            "a",         "<b/></r>" },
        { "<r>",                 "<![CDATA[a]]>", "</r>" },
        { "<r><![CDATA[",        "]>",        "]]></r>" },
        { "<r a='",              "b",         "' c='&lt;'/>" },
        { "<r><!--",             "->",        "--></r>" },
        { "<r><?p ",             ">",         "?></r>" },
        { "<!DOCTYPE r [",       "<!-- ' -->", "]><r/>" },
        { "<!DOCTYPE r [<!E '",  "]>",        "'>]><r/>" },
        { "<!DOCTYPE ",          "r",         "><r/>" },
        { "<!DOCTYPE r '",       ">",         "'><r/>" },
        { "<!DOCTYPE r []",      " ",         "><r/>" },
        { "<",                   "r",         " a='b'>c</r>" },
        { "<r",                  " ",         "a='b' c='d'/>" },
        { "<r ",                 "a",         "='b' c='d'/>" },
        { "<r a",                " ",         "='b' c='d'/>" },
        { "<r a=",               " ",         "'b' c='d'/>" },
        { "<r a=",               "b",         " c='d'/>" },
        { "<r a",                " ",         "b='c'/>" },
        { "<r a='b'/",           "c='",       ">" }
    };
    size_t i;
    int function;
    for (i = 0; i < sizeof(contents) / sizeof(contents[0]); i++) {
        trace whole;
        size_t len;
        trace_init(&whole);
        trace_puts(&whole, contents[i][0]);
        while (whole.len < 3 * 4096) {
            trace_puts(&whole, contents[i][1]);
        }
        trace_puts(&whole, contents[i][2]);
        /* 0: same function again (as required), else also a call of another function each time data is missing */
        for (function = 0; function < 5; function++) {
            tfsxml_string strings[2][4];
            int pass, count[2];
            memset(strings, 0, sizeof(strings));
            for (pass = 0; pass < 2; pass++) {
                /* pass 0: all data at once */
                int result, step = 0;
                count[pass] = 0;
                len = pass ? 4096 - 40 : whole.len;
                CHECK(!tfsxml_init(&seq_p, whole.buf, len, 0));
                for (;;) {
                    tfsxml_string* s = &strings[pass][count[pass]];
                    switch (step) {
                        case 0:  result = tfsxml_next(&seq_p, s); break;
                        case 1:  result = tfsxml_attr(&seq_p, &seq_n, s); break;
                        case 2:  result = tfsxml_value(&seq_p, s); break;
                        default: result = tfsxml_next(&seq_p, &seq_n);
                    }
                    if (result == 1 && len < whole.len) {
                        if (function == 1) {
                            tfsxml_text(&seq_p, &seq_v);
                        }
                        else if (function == 2) {
                            tfsxml_leave(&seq_p);
                        }
                        else if (function == 3 && step) {
                            tfsxml_value(&seq_p, &seq_v);
                        }
                        else if (function == 4 && step == 2) {
                            tfsxml_next(&seq_p, &seq_v);
                        }
                        seq_p.len += (unsigned)(len % 4096 > 4096 - 40 || len % 4096 < 40 ? 1 : (whole.len - len < 64 ? whole.len - len : 64));
                        len = (size_t)(seq_p.buf - whole.buf) + seq_p.len;
                        continue;
                    }
                    if (!result && step < 3) {
                        count[pass]++;
                        if (step == 0 && (s->buf[0] == '!' || s->buf[0] == '?')) {
                            continue;
                        }
                    }
                    if (step == 3 || count[pass] == 4) {
                        break;
                    }
                    if (step != 1 || result) {
                        step++;
                    }
                }
                CHECK(seq_p.buf + seq_p.len <= whole.buf + whole.len);
            }
            if (!function) {
                /* The calls of other functions are not allowed, there is only no crash */
                CHECK(count[0] == count[1] && count[0] >= 1);
                for (pass = 0; pass < 4; pass++) {
                    CHECK(strings[0][pass].buf == strings[1][pass].buf && strings[0][pass].len == strings[1][pass].len && strings[0][pass].flags == strings[1][pass].flags);
                }
            }
        }
        trace_free(&whole);
    }
}

/** -------------------------------------------------------------------------
        Main
------------------------------------------------------------------------- **/

/** -------------------------------------------------------------------------
        Comparison, decoding in a buffer, conversions
------------------------------------------------------------------------- **/

static int int64_is(const char* s, tfsxml_int64 expected) {
    const tfsxml_string a = make(s);
    tfsxml_int64 result = 42;
    return !tfsxml_to_int64(&a, &result) && result == expected;
}

static int uint64_is(const char* s, tfsxml_uint64 expected) {
    const tfsxml_string a = make(s);
    tfsxml_uint64 result = 42;
    return !tfsxml_to_uint64(&a, &result) && result == expected;
}

static int double_is(const char* s, double expected) {
    const tfsxml_string a = make(s);
    double result = 42;
    return !tfsxml_to_double(&a, &result) && result == expected;
}

/* Result is not modified if the content is not converted */
static int is_not_number(const char* s, int with_double) {
    const tfsxml_string a = make(s);
    tfsxml_int64 i = 42;
    tfsxml_uint64 u = 42;
    double d = 42;
    return tfsxml_to_int64(&a, &i) == -1 && i == 42 && tfsxml_to_uint64(&a, &u) == -1 && u == 42
        && (!with_double || (tfsxml_to_double(&a, &d) == -1 && d == 42));
}

static int bool_is(const char* s, int expected) {
    const tfsxml_string a = make(s);
    int result = 42;
    return tfsxml_to_bool(&a, &result) == (expected == 42 ? -1 : 0) && result == expected;
}

static void test_conversions(void) {
    static const char* const not_numbers[] = {
        "", " ", "-", "+", "a", "1a", "a1", "--1", "+-1", "1 2", ".", "-.", "e1", "1e", "1e+", "1e1.5", "1.2.3", "0x10", "1,5", "inf", "nan", "null", "true"
    };
    static const char* const not_integers[] = { "1.0", "1e3", "0.5", "18446744073709551616", "99999999999999999999999" };
    const tfsxml_uint64 int64_max = ~(tfsxml_uint64)0 >> 1;
    const tfsxml_int64 int64_min = -(tfsxml_int64)int64_max - 1;
    tfsxml_string a;
    tfsxml_int64 i64 = 42;
    tfsxml_uint64 u64 = 42;
    double d = 42;
    int i;
    unsigned pos;

    CHECK(int64_is("0", 0) && int64_is("-0", 0) && int64_is("12", 12) && int64_is("-12", -12) && int64_is("+7", 7) && int64_is(" \t\r\n12 \n", 12) && int64_is("0012", 12));
    CHECK(int64_is("9223372036854775807", (tfsxml_int64)int64_max) && int64_is("-9223372036854775808", int64_min));
    CHECK(uint64_is("0", 0) && uint64_is("-0", 0) && uint64_is("18446744073709551615", ~(tfsxml_uint64)0));
    a = make("9223372036854775808");
    CHECK(tfsxml_to_int64(&a, &i64) == -1 && i64 == 42);
    a = make("-9223372036854775809");
    CHECK(tfsxml_to_int64(&a, &i64) == -1 && i64 == 42);
    a = make("-1");
    CHECK(tfsxml_to_uint64(&a, &u64) == -1 && u64 == 42);
    for (i = 0; i < (int)(sizeof(not_numbers) / sizeof(*not_numbers)); i++) {
        CHECK(is_not_number(not_numbers[i], 1));
    }
    for (i = 0; i < (int)(sizeof(not_integers) / sizeof(*not_integers)); i++) {
        CHECK(is_not_number(not_integers[i], 0));
    }
    a = make("12");
    a.buf = NULL;
    a.len = 0;
    CHECK(tfsxml_to_int64(&a, &i64) == -1 && tfsxml_to_uint64(&a, &u64) == -1 && tfsxml_to_double(&a, &d) == -1 && tfsxml_to_bool(&a, &i) == -1);

    CHECK(double_is("0", 0) && double_is("-0.0", 0) && double_is("0e999999999999", 0) && double_is("1", 1) && double_is("-1.5", -1.5) && double_is(".5", .5) && double_is("5.", 5) && double_is(" 12.25 ", 12.25));
    CHECK(double_is("1e3", 1000) && double_is("1E+3", 1000) && double_is("25e-2", .25) && double_is("0.1", .1) && double_is("3.14159", 3.14159) && double_is("1e22", 1e22));
    CHECK(double_is("1000000000000000000000000e-24", 1) && double_is("0.000000000000000000000000000001e30", 1));
    CHECK(double_is("1e-99999999999999999999", 0) && is_not_number("1e99999999999999999999", 1) && is_not_number("1e309", 1) && is_not_number("-1e400", 1));
#ifndef TFSXML_NO_LIBC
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
#ifndef TFSXML_NO_LIBC
        trace_puts(&t, "1");
        CHECK(double_is(t.buf, 9007199254740994.));
#endif
        trace_free(&t);
    }

    CHECK(bool_is("true", 1) && bool_is("false", 0) && bool_is(" true\n", 1) && bool_is("", 42) && bool_is("TRUE", 42) && bool_is("truee", 42) && bool_is("tru", 42) && bool_is("2", 42));
    CHECK(bool_is("1", 1) && bool_is("0", 0));

    /* Comparison */
    CHECK(tfsxml_equal(make("abc"), "abc") && tfsxml_equal(make(""), "") && !tfsxml_equal(make("abc"), "ab") && !tfsxml_equal(make("ab"), "abc") && !tfsxml_equal(make("abc"), "abd") && !tfsxml_equal(make(""), "a") && !tfsxml_equal(make("a"), ""));
    a = make("a\0b");
    a.len = 3;
    CHECK(!tfsxml_equal(a, "a") && tfsxml_equal(a, "a") == 0);
    a.buf = NULL;
    a.len = 0;
    CHECK(!tfsxml_equal(a, "") && !tfsxml_equal(a, "a"));

    /* Decoded content */
    CHECK(!tfsxml_init(&seq_p, "<a b='1&lt;2' c='1&#50;'/>", 26, 0) && !tfsxml_next(&seq_p, &seq_n) && !tfsxml_attr(&seq_p, &seq_n, &a));
    CHECK(tfsxml_equal(a, "1<2") && !tfsxml_equal(a, "1<") && !tfsxml_equal(a, "1<23") && !tfsxml_equal(a, "1>2") && !tfsxml_equal(a, "") && !tfsxml_equal(a, a.buf));
    for (pos = 0; pos <= 5; pos++) {
        char buf[6];
        memset(buf, '#', sizeof(buf));
        CHECK(tfsxml_decode_buffer(pos ? buf : NULL, pos, &a) == 3);
        if (pos) {
            const unsigned len = pos > 3 ? 3 : pos - 1;
            CHECK(!memcmp(buf, "1<2", len) && !buf[len] && buf[len + 1] == '#');
        }
    }
    CHECK(!tfsxml_attr(&seq_p, &seq_n, &a));
    CHECK(!tfsxml_to_int64(&a, &i64) && i64 == 12 && !tfsxml_to_uint64(&a, &u64) && u64 == 12 && !tfsxml_to_double(&a, &d) && d == 12);
    {
        /* Any count of whitespaces around an encoded content, 64 characters without them */
        static const char* const contents[] = { "1", "&#49;", "<![CDATA[1]]>", "1&#32;1", "1<![CDATA[ ]]>1", "0000000000000000000000000000000000000000000000000000000000000&#48;01", "0000000000000000000000000000000000000000000000000000000000000&#48;001" };
        static const char* const spaces[] = { "&#32;", "<![CDATA[ \n]]>", " ", "\n", "\t&#9;" };
        unsigned content, space;
        trace t;
        trace_init(&t);
        for (content = 0; content < sizeof(contents) / sizeof(*contents); content++) {
            for (space = 0; space < sizeof(spaces) / sizeof(*spaces); space++) {
                const int expected = content < 3 || content == 5 ? 0 : -1;
                t.len = 0;
                trace_puts(&t, "<a>");
                for (i = 0; i < 100; i++) {
                    trace_puts(&t, spaces[space]);
                }
                trace_puts(&t, contents[content]);
                for (i = 0; i < 100; i++) {
                    trace_puts(&t, spaces[space]);
                }
                trace_puts(&t, "</a>");
                CHECK(!tfsxml_init(&seq_p, t.buf, t.len, 0) && !tfsxml_next(&seq_p, &seq_n) && !tfsxml_value(&seq_p, &a));
                i64 = expected ? 1 : 0;
                u64 = expected ? 1 : 0;
                d = expected ? 1 : 0;
                i = expected || content == 5 ? 1 : 0;
                if (a.flags & TFSXML_ENCODED) {
                    CHECK(tfsxml_to_int64(&a, &i64) == expected && i64 == 1 && tfsxml_to_uint64(&a, &u64) == expected && u64 == 1);
                    CHECK(tfsxml_to_double(&a, &d) == expected && d == 1 && tfsxml_to_bool(&a, &i) == (content < 3 ? 0 : -1) && i == 1);
                }
            }
        }
        trace_free(&t);
    }
}

/** -------------------------------------------------------------------------
        More data, end of the data
------------------------------------------------------------------------- **/

/* The count of entered elements is limited, a deeper one is skipped */
static void test_depth(void) {
    static const int depths[] = { 1, 31, 32, 1023, 1024, 100000 };
    trace t;
    int i, d;
    trace_init(&t);
    for (d = 0; d < (int)(sizeof(depths) / sizeof(*depths)); d++) {
        const int depth = depths[d];
        const int entered = depth < 1023 ? depth : 1023;
        t.len = 0;
        for (i = 0; i < depth; i++) {
            trace_puts(&t, "<a>");
        }
        for (i = 0; i < depth; i++) {
            trace_puts(&t, "</a>");
        }
        CHECK(!tfsxml_init(&seq_p, t.buf, t.len, 0) && tfsxml_finish(&seq_p));
        for (i = 0; i < entered; i++) {
            CHECK(!tfsxml_next(&seq_p, &seq_n) && !tfsxml_enter(&seq_p));
        }
        if (depth > entered) {
            CHECK(!tfsxml_next(&seq_p, &seq_n) && tfsxml_enter(&seq_p) == -1);
        }
        for (i = 0; i < entered; i++) {
            CHECK(tfsxml_next(&seq_p, &seq_n) == -1 && tfsxml_equal(seq_n, "a"));
        }
        CHECK(!tfsxml_finish(&seq_p) && tfsxml_leave(&seq_p) == -1);
    }
    trace_free(&t);
}

static void test_finish(void) {
    static const char xml[] = "<a>b</a> c &amp; ";
    tfsxml_parser p;
    tfsxml_string n, v;
    trace t;
    char buf[64];

    /* Type */
    CHECK(!tfsxml_init(&p, "<?a?><!--b--><!DOCTYPE c><!-><!><d/>", 36, 0));
    CHECK(!tfsxml_next(&p, &n) && tfsxml_type(&n) == TFSXML_INSTRUCTION);
    CHECK(!tfsxml_next(&p, &n) && tfsxml_type(&n) == TFSXML_COMMENT);
    CHECK(!tfsxml_next(&p, &n) && tfsxml_type(&n) == TFSXML_DECLARATION);
    CHECK(!tfsxml_next(&p, &n) && tfsxml_type(&n) == TFSXML_DECLARATION);
    CHECK(!tfsxml_next(&p, &n) && tfsxml_type(&n) == TFSXML_DECLARATION);
    CHECK(!tfsxml_next(&p, &n) && tfsxml_type(&n) == TFSXML_ELEMENT);
    n.flags = 0;
    CHECK(tfsxml_type(&n) == TFSXML_NONE && (tfsxml_type)(&n) == TFSXML_NONE);

    /* Whole content */
    CHECK(!tfsxml_init(&p, "<a/> ", 5, 0) && tfsxml_finish(&p) == TFSXML_MORE);
    CHECK(tfsxml_next(&p, &n) == TFSXML_OK && tfsxml_finish(&p) == TFSXML_MORE);
    n.len = 42;
    CHECK(tfsxml_next(&p, &n) == TFSXML_END && !n.buf && !n.len && tfsxml_finish(&p) == TFSXML_OK && tfsxml_next(&p, &n) == TFSXML_END);

    /* Truncated content */
    CHECK(!tfsxml_init(&p, "<a><b>c", 7, 0) && tfsxml_finish(&p) == 1 && !tfsxml_next(&p, &n) && !tfsxml_enter(&p) && !tfsxml_next(&p, &n));
    CHECK(tfsxml_value(&p, &v) == TFSXML_MORE && tfsxml_finish(&p) == 1 && tfsxml_next(&p, &n) == TFSXML_MORE && tfsxml_leave(&p) == TFSXML_MORE && tfsxml_finish(&p) == 1);
    CHECK(!tfsxml_init(&p, "<a/><", 5, 0) && tfsxml_finish(&p) == 1 && !tfsxml_next(&p, &n) && tfsxml_next(&p, &n) == TFSXML_MORE && tfsxml_finish(&p) == 1);

    /* Text after the root element */
    memcpy(buf, xml, sizeof(xml));
    CHECK(!tfsxml_init(&p, buf, 4, 0) && !tfsxml_next(&p, &n) && tfsxml_value(&p, &v) == TFSXML_MORE);
    CHECK(tfsxml_feed(&p, xml, 0) == -1 && p.buf == buf + 3);
    CHECK(!tfsxml_feed(&p, xml + 3, 5) && !tfsxml_value(&p, &v) && tfsxml_equal(v, "b"));
    CHECK(tfsxml_text(&p, &v) == TFSXML_MORE);
    CHECK(!tfsxml_feed(&p, xml + 8, (unsigned)sizeof(xml) - 9) && tfsxml_text(&p, &v) == TFSXML_MORE && tfsxml_finish(&p) == 1);
    CHECK(!tfsxml_text(&p, &v) && tfsxml_equal(v, " c & ") && tfsxml_text(&p, &v) == TFSXML_END && tfsxml_next(&p, &n) == TFSXML_END && !tfsxml_finish(&p));

    /* More data after the end */
    CHECK(!tfsxml_feed(&p, "<d/>", 4) && !tfsxml_next(&p, &n) && tfsxml_equal(n, "d") && tfsxml_next(&p, &n) == TFSXML_MORE);

    /* Another function is called after a long text without its end */
    trace_init(&t);
    trace_puts(&t, "<a><b/>");
    while (t.len < 3 * 4096) {
        trace_puts(&t, " \nc/");
    }
    trace_puts(&t, "</a>");
    CHECK(!tfsxml_init(&p, t.buf, (unsigned)t.len - 4, 0) && !tfsxml_next(&p, &n) && !tfsxml_enter(&p) && !tfsxml_next(&p, &n) && tfsxml_text(&p, &v) == TFSXML_MORE);
    p.len += 4;
    CHECK(tfsxml_next(&p, &n) == TFSXML_END && tfsxml_equal(n, "a") && !p.len);
    trace_free(&t);

    /* Long whitespaces after the end */
    trace_init(&t);
    trace_puts(&t, "<a/>");
    while (t.len < 3 * 4096) {
        trace_puts(&t, " \n");
    }
    CHECK(!tfsxml_init(&p, t.buf, t.len, 0) && !tfsxml_next(&p, &n) && tfsxml_text(&p, &v) == TFSXML_MORE && !tfsxml_finish(&p));
    CHECK(!tfsxml_text(&p, &v) && v.len == t.len - 4 && !p.len && !tfsxml_finish(&p));
    trace_free(&t);
}

/** -------------------------------------------------------------------------
        Long contents, their code depends on the processor
------------------------------------------------------------------------- **/

/* Skip of elements: the content is skipped by blocks if the processor permits it, so each markup must be tested at each place of a block */
static void test_skip(void) {
    static const char* const items[] = {
        "<b></b>", "<b/>", "<b />", "<b><c/></b >", "<b c=\"1\"></b>", "<b c=\"1\"/>", "<b c=\"1\" d=\"2\" />",
        "<b c=\"/>\"></b>", "<b c=\"</a>\" d=\"<b>\"/>", "<b c='\"'></b>", "<b c='>' d=\"'\"/>", "<b c=\"'\"></b>", "<b c = \">\"></b>",
        "<b c=1></b>", "<b c=/>", "<b c=\"1\"d=\"/>\"/>", "<b c></b>", "<b c d=\"=\"/>", "<b/ c=\">\"/>", "<b c=\"1\"/ >",
        "<b=\"></b>", "<b\"c></b>", "<b\nc=\"</a>\"></b>", "<!--</a>\"-->", "<![CDATA[</a>]]>", "<?b </a> ?>", "<!b \">", "\" > / = '", "<b>\"</b>",
        "<b c=\"1\">d=\"</b>", "<b c=1\"><b c=2\"/></b>", "<b=\"><b=\"/></b>", "<?b <c> ?>", "<!--<c>-->", "<![CDATA[<c>]]>"
    };
    static const char tail[] = "<b f=\"2\">text</b><b>text</b></a><z g=\"3\"/><y><b/><b/><b/><b/><b/><b/><b/><b/><b/><b/><b/><b/></y>";
    static char xml[400];
    unsigned kind, place, size, errors = 0;
    for (kind = 0; kind < sizeof(items) / sizeof(items[0]); kind++) {
        for (place = 0; place < 140; place++) {
            const unsigned len = (unsigned)strlen(items[kind]);
            char* q = xml;
            memcpy(q, "<a>", 3);
            q += 3;
            if (place & 1) {
                *q++ = ' ';
            }
            while ((unsigned)(q - xml) < 3 + place) { /* Always other markups before, else the blocks are not used in the same way */
                const unsigned left = 3 + place - (unsigned)(q - xml);
                memcpy(q, left >= 14 ? "<b e=\"1\"></b> " : "              ", left >= 14 ? 14 : left);
                q += left >= 14 ? 14 : left;
            }
            memcpy(q, items[kind], len);
            q += len;
            memcpy(q, tail, sizeof(tail) - 1);
            q += sizeof(tail) - 1;
            for (size = 0; size < 2; size++) { /* Whole content, then byte by byte */
                tfsxml_parser p;
                tfsxml_string n;
                unsigned avail = size ? 3 : (unsigned)(q - xml);
                int result;
                if (tfsxml_init(&p, xml, avail, 0) || tfsxml_next(&p, &n) || n.len != 1 || n.buf[0] != 'a') {
                    errors++;
                    continue;
                }
                while ((result = tfsxml_next(&p, &n)) == TFSXML_MORE && avail < (unsigned)(q - xml)) {
                    avail++;
                    tfsxml_feed(&p, p.buf, (unsigned)(xml + avail - p.buf));
                }
                if (result || n.len != 1 || n.buf[0] != 'z') {
                    errors++;
                }
            }
        }
    }
    CHECK(!errors);
}

static void test_long_contents(void) {
    static char xml[400], expected[400], decoded[400];
    static const char* const items[4] = { "", "&amp;", "<![CDATA[&]]>", "&" };
    static const unsigned lengths[4] = { 0, 5, 13, 1 };
    unsigned kind, size, i, errors = 0;
    for (kind = 0; kind < 4; kind++) {
        for (size = 0; size < 150; size++) {
            for (i = 0; i <= size; i++) { /* Place of the item */
                tfsxml_parser p;
                tfsxml_string n, v, v2;
                const unsigned len = lengths[kind];
                char* q = xml;
                memcpy(q, "<a b=\"", 6);
                q += 6;
                memset(q, 'x', size + len);
                if (kind == 1) {
                    memcpy(q + i, items[kind], len);
                    q += len;
                }
                q += size;
                memcpy(q, "\">", 2);
                q += 2;
                memset(q, 'y', size + len);
                memcpy(q + i, items[kind], len);
                q += size + len;
                memcpy(q, "</a>", 4);
                q += 4;

                memset(expected, 'x', size + 1);
                expected[i] = '&';
                expected[size + (kind == 1)] = '\0';
                if (kind != 1) {
                    expected[i] = i < size ? 'x' : '\0';
                }
                if (tfsxml_init(&p, xml, (unsigned)(q - xml), 0) || tfsxml_next(&p, &n) || tfsxml_attr(&p, &n, &v)
                    || tfsxml_decode_buffer(decoded, v.len + 1, &v) != strlen(expected) || strcmp(decoded, expected)) {
                    errors++;
                    continue;
                }
                memset(expected, 'y', size + 1);
                if (kind) {
                    expected[i] = '&';
                }
                expected[size + (kind != 0)] = '\0';
                if (tfsxml_value(&p, &v2) || tfsxml_decode_buffer(decoded, v2.len + 1, &v2) != strlen(expected) || strcmp(decoded, expected)
                    || tfsxml_next(&p, &n) != TFSXML_MORE) {
                    errors++;
                }
            }
        }
    }
    CHECK(!errors);
}

/* Pseudo-random value lower than max, the values are the same ones for each run */
static unsigned test_random(unsigned* seed, unsigned max) {
    *seed = *seed * 1103515245u + 12345u;
    return (*seed >> 16) % max;
}

/* All the ways to decode v provide the expected content. All the buffers have the exact size, the decoded content is truncated in one having this size */
static int content_is(const tfsxml_string* v, const char* expected, unsigned len, int is_encoded, unsigned size) {
    static const unsigned rooms[] = { 1, 63, 64 }; /* Bytes after the content, the code is not the same from 64 */
    const unsigned size_len = len < size ? len : size - 1;
    char* const raw = (char*)malloc(v->len + !v->len);
    char* const part = (char*)malloc(size);
    int ok = raw && part && !(v->flags & TFSXML_ENCODED) == !is_encoded;
    if (ok) {
        tfsxml_string copy = *v;
        trace out;
        unsigned i;
        copy.buf = raw;
        memcpy(raw, v->buf, v->len);
        trace_init(&out);
        tfsxml_decode(&out, &copy, decode_append);
        ok = out.len == len && (!len || !memcmp(out.buf, expected, len)) && tfsxml_equal(copy, expected)
            && tfsxml_decode_buffer(part, size, &copy) == len && !memcmp(part, expected, size_len) && !part[size_len];
        trace_free(&out);
        for (i = 0; i < sizeof(rooms) / sizeof(rooms[0]); i++) {
            char* const whole = (char*)malloc(v->len + rooms[i]);
            ok = ok && whole && tfsxml_decode_buffer(whole, v->len + rooms[i], &copy) == len && !memcmp(whole, expected, (size_t)len + 1);
            free(whole);
        }
    }
    free(raw);
    free(part);
    return ok;
}

/* Contents made of texts, references and CDATA sections with various lengths, in the whole buffer then with more data at each call */
static void test_mixed_contents(void) {
    static const char* const items[][2] = { /* Content, decoded content */
        { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&apos;", "'" }, { "&#65;", "A" }, { "&#xE9;", "\xC3\xA9" }, { "&#x1F600;", "\xF0\x9F\x98\x80" },
        { "&", "&" }, { "&amp", "&amp" }, { "&am;", "&am;" }, { "&aa;", "&aa;" }, { "&#x;", "&#x;" }, { "&apos;;", "';" }, { "]]>", "]]>" },
        { "<![CDATA[]]>", "" }, { "<![CDATA[x]]>", "x" }, { "<![CDATA[]]]]>", "]]" }, { "<![CDATA[]>&amp;]]>", "]>&amp;" }, { "<![CDATA[<![CDATA[]] >]>]]>", "<![CDATA[]] >]>" }
    };
    enum { item_count = sizeof(items) / sizeof(items[0]), first_cdata = 15 };
    static char xml[8000], content[4000], expected[4000];
    unsigned seed = 1, i, errors = 0;
    CHECK(!start("<a><![CDATA[&lt;]]>x]]></a>") && next_is("a") && !tfsxml_value(&seq_p, &seq_v) && content_is(&seq_v, "&lt;x]]>", 8, 1, 20));
    for (i = 4; i < 4 * 200; i++) { /* A reference which is not valid is kept, so the decoded content is as long as the content */
        const unsigned len = i / 4, place = (len - 1) * (i % 4) / 3;
        unsigned j;
        for (j = 0; j < len; j++) {
            content[j] = (char)(j == place ? '&' : 'a' + j % 23);
        }
        content[len] = '\0';
        strcpy(xml, "<a>");
        strcat(xml, content);
        strcat(xml, "</a>");
        errors += start(xml) || !next_is("a") || tfsxml_value(&seq_p, &seq_v) || !content_is(&seq_v, content, len, 1, 1 + len / 2);
    }
    for (i = 0; i < 6000; i++) {
        const unsigned with_text = test_random(&seed, 3), kinds = test_random(&seed, 3) ? item_count + 1 : first_cdata, step = 1 + test_random(&seed, 100);
        unsigned count = test_random(&seed, 12), size, avail, len = 0, expected_len = 0, has_cdata = 0, is_encoded = 0;
        char* buf;
        tfsxml_parser p;
        tfsxml_string n, v;
        int result, ok;

        for (;; count--) {
            const unsigned text_len = with_text ? test_random(&seed, test_random(&seed, 4) ? 24 : 150) : 0;
            const unsigned item = test_random(&seed, kinds);
            unsigned j;
            for (j = 0; j < text_len; j++) {
                content[len + j] = expected[expected_len + j] = (char)('a' + j % 23); /* So the blocks are not the same ones */
            }
            len += text_len;
            expected_len += text_len;
            if (!count) {
                break;
            }
            if (item == item_count) { /* Long CDATA section */
                const unsigned cdata_len = test_random(&seed, 150);
                memcpy(content + len, "<![CDATA[", 9);
                memset(content + len + 9, 'y', cdata_len);
                memcpy(content + len + 9 + cdata_len, "]]>", 3);
                memset(expected + expected_len, 'y', cdata_len);
                len += cdata_len + 12;
                expected_len += cdata_len;
            }
            else {
                memcpy(content + len, items[item][0], strlen(items[item][0]));
                memcpy(expected + expected_len, items[item][1], strlen(items[item][1]));
                len += (unsigned)strlen(items[item][0]);
                expected_len += (unsigned)strlen(items[item][1]);
            }
            has_cdata |= item >= first_cdata;
            is_encoded |= item != first_cdata - 1;
        }
        expected[expected_len] = '\0';

        /* There is no CDATA section in an attribute */
        strcpy(xml, "<a b=\"");
        size = 6;
        if (!has_cdata) {
            memcpy(xml + size, content, len);
            size += len;
        }
        memcpy(xml + size, "\">", 2);
        memcpy(xml + size + 2, content, len);
        memcpy(xml + size + 2 + len, "</a>&<c/>", 9); /* The reference is not in the content */
        size += len + 11;

        buf = (char*)malloc(size); /* Exact size, so a read outside of it is detected by the sanitizers */
        if (!buf) {
            errors++;
            break;
        }
        memcpy(buf, xml, size);
        ok = !tfsxml_init(&p, buf, size, 0) && !tfsxml_next(&p, &n) && !tfsxml_attr(&p, &n, &v)
            && (has_cdata ? !v.len : v.len == len && content_is(&v, expected, expected_len, (int)is_encoded, 1 + test_random(&seed, expected_len + 2)))
            && !tfsxml_value(&p, &v) && v.len == len && content_is(&v, expected, expected_len, (int)is_encoded, 1 + test_random(&seed, expected_len + 2))
            && !tfsxml_next(&p, &n) && tfsxml_equal(n, "c");

        avail = 1;
        ok = ok && !tfsxml_init(&p, buf, avail, 0);
        #define MORE_DATA(CALL) \
            while ((result = CALL) == TFSXML_MORE && avail < size) { \
                avail = avail + step < size ? avail + step : size; \
                ok = ok && !tfsxml_feed(&p, p.buf, (unsigned)(buf + avail - p.buf)); \
            }
        MORE_DATA(tfsxml_next(&p, &n))
        ok = ok && !result;
        MORE_DATA(tfsxml_attr(&p, &n, &v))
        ok = ok && !result && (has_cdata ? !v.len : v.len == len && content_is(&v, expected, expected_len, (int)is_encoded, 1));
        if ((i & 1) && len) {
            MORE_DATA(tfsxml_enter(&p))
            ok = ok && !result;
            MORE_DATA(tfsxml_text(&p, &v))
        }
        else {
            MORE_DATA(tfsxml_value(&p, &v))
        }
        #undef MORE_DATA
        ok = ok && !result && v.len == len && content_is(&v, expected, expected_len, (int)is_encoded, 1);
        errors += !ok;
        free(buf);
    }
    CHECK(!errors);
}

/* Texts not complete, the buffer has the exact size and it may finish with the first character of a markup */
static void test_truncated_texts(void) {
    static const char* const markups[] = { "", "<", "<!", "<![CDATA", "&", "&amp" };
    unsigned kind, len, errors = 0;
    for (kind = 0; kind < sizeof(markups) / sizeof(markups[0]); kind++) {
        for (len = 0; len < 150; len++) {
            const unsigned markup_len = (unsigned)strlen(markups[kind]), size = 3 + len + markup_len;
            char* const buf = (char*)malloc(size);
            tfsxml_parser p;
            tfsxml_string n, v;
            if (!buf) {
                errors++;
                break;
            }
            memcpy(buf, "<a>", 3);
            memset(buf + 3, 'x', len);
            memcpy(buf + 3 + len, markups[kind], markup_len);
            errors += !(!tfsxml_init(&p, buf, size, 0) && !tfsxml_next(&p, &n) && tfsxml_value(&p, &v) == TFSXML_MORE);
            errors += !(!tfsxml_init(&p, buf, size, 0) && !tfsxml_next(&p, &n) && !tfsxml_enter(&p) && tfsxml_text(&p, &v) == TFSXML_MORE);
            free(buf);
        }
    }
    CHECK(!errors);
}

/* Comments, CDATA sections and processing instructions having what looks like their end at each place */
static void test_ends(void) {
    static const char* const marks[3][2] = { { "<!--", "-->" }, { "<![CDATA[", "]]>" }, { "<?", "?>" } };
    static const char* const others[3][5] = { { "-", "--", "->", ">", "- ->" }, { "]", "]]", "]>", ">", "]] >" }, { "?", "??", "? >", ">", ">?" } };
    static char xml[200];
    unsigned kind, other, len, place, errors = 0;
    for (kind = 0; kind < 3; kind++) {
        for (other = 0; other < 5; other++) {
            for (len = 0; len < 70; len++) {
                for (place = 0; place <= len; place++) {
                    tfsxml_parser p;
                    tfsxml_string n;
                    unsigned size;
                    char* buf;
                    int result = TFSXML_END, ok;
                    n.buf = NULL;
                    n.len = 0;
                    strcpy(xml, "<a>");
                    strcat(xml, marks[kind][0]);
                    size = (unsigned)strlen(xml);
                    memset(xml + size, 'x', len);
                    strcpy(xml + size + place, others[kind][other]);
                    size += place + (unsigned)strlen(others[kind][other]);
                    memset(xml + size, 'x', len - place);
                    strcpy(xml + size + len - place, marks[kind][1]);
                    size += len - place + (unsigned)strlen(marks[kind][1]);

                    /* The end is not complete, then it is complete and an element is just after it */
                    buf = (char*)malloc(size - 1);
                    if (!buf) {
                        errors++;
                        break;
                    }
                    memcpy(buf, xml, size - 1);
                    ok = !tfsxml_init(&p, buf, size - 1, 0) && !tfsxml_next(&p, &n) && !tfsxml_enter(&p) && tfsxml_next(&p, &n) == TFSXML_MORE;
                    free(buf);
                    strcpy(xml + size, "<b/></a>");
                    ok = ok && !tfsxml_init(&p, xml, size + 8, 0) && !tfsxml_next(&p, &n) && !tfsxml_enter(&p);
                    while (ok && !(result = tfsxml_next(&p, &n)) && n.buf[0] != 'b') {
                    }
                    errors += !(ok && !result && n.buf == xml + size + 1 && n.len == 1);
                }
            }
        }
    }
    CHECK(!errors);
}

/* Name, attributes and value with these lengths of spaces, element name, attribute name, value, and what follows: the usual cases are read by blocks if there
 * is enough content. The buffer has the exact size, so a read outside of it is detected by the sanitizers */
static int lengths_are_right(const char* space, unsigned spaces, unsigned name, unsigned attr, unsigned value, char quote, unsigned tail) {
    const unsigned space_len = (unsigned)strlen(space);
    const unsigned size = 1 + name + 2 * spaces * space_len + 2 * (attr + 3 + value) + 2 + 1 + value + 2 + name + 1 + tail;
    char* const xml = (char*)malloc(size);
    char* q = xml;
    const char* places[5];
    tfsxml_parser p;
    tfsxml_string n, v;
    unsigned i, j;
    int ok;
    if (!xml) {
        return 0;
    }
    memset(&p, 0, sizeof(p));
    *q++ = '<';
    memset(q, 'n', name);
    q += name;
    for (j = 0; j < 2; j++) {
        for (i = 0; i < spaces; i++) {
            memcpy(q, space, space_len);
            q += space_len;
        }
        places[j] = q;
        memset(q, 'a' + (int)j, attr);
        q += attr;
        *q++ = '=';
        *q++ = quote;
        memset(q, 'v', value);
        q += value;
        *q++ = quote;
    }
    *q++ = ' ';
    *q++ = '>';
    places[2] = q;
    *q++ = 't';
    memset(q, 't', value);
    q += value;
    places[3] = q;
    *q++ = '<';
    *q++ = '/';
    memset(q, 'n', name);
    q += name;
    *q++ = '>';
    places[4] = q;
    memset(q, ' ', tail);

    ok = q + tail == xml + size && !tfsxml_init(&p, xml, size, 0) && !tfsxml_next(&p, &n) && n.buf == xml + 1 && n.len == name && p.buf == n.buf + n.len;
    for (j = 0; j < 2; j++) {
        ok = ok && !tfsxml_attr(&p, &n, &v) && n.buf == places[j] && n.len == attr && v.buf == n.buf + attr + 2 && v.len == value && p.buf == v.buf + v.len + 1
            && !(v.flags & TFSXML_ENCODED);
    }
    ok = ok && tfsxml_attr(&p, &n, &v) == -1 && p.buf == places[2];
    if (tail & 1) {
        ok = ok && !tfsxml_value(&p, &v) && v.buf == places[2] && v.len == value + 1 && !(v.flags & TFSXML_ENCODED);
    }
    else {
        ok = ok && !tfsxml_enter(&p) && !tfsxml_text(&p, &v) && v.buf == places[2] && v.len == value + 1 && p.buf == places[3]
            && tfsxml_next(&p, &n) == -1 && n.buf == places[3] + 2 && n.len == name && p.buf == places[4];
    }
    ok = ok && p.buf + p.len == xml + size && tfsxml_next(&p, &n) == TFSXML_MORE && p.buf >= places[4] && !tfsxml_finish(&p);
    free(xml);
    return ok;
}

static void test_lengths(void) {
    static const char* const spaces[] = { " ", "\n", "\t", "\r\n" };
    unsigned len, tail, kind, errors = 0;
    for (len = 0; len < 80; len++) {
        for (tail = 0; tail < 80; tail++) {
            for (kind = 0; kind < sizeof(spaces) / sizeof(spaces[0]); kind++) {
                errors += !lengths_are_right(spaces[kind], len + 1, 3, 2, 5, '"', tail);
            }
            for (kind = 0; kind < 2; kind++) {
                const char quote = kind ? '\'' : '"';
                errors += !lengths_are_right(" ", 1, len + 1, 1, 0, quote, tail);
                errors += !lengths_are_right(" ", 1, 1, len + 1, 1, quote, tail);
                errors += !lengths_are_right(" ", 1, 1, 4, len, quote, tail);
            }
        }
    }
    CHECK(!errors);
}

/* End tag longer or shorter than the last start tag, with another ">" where it would finish if it had the same length as this start tag (the length of
 * the last start tag is used for predicting the length of the end tag) */
static void test_end_tags(void) {
    static const char letters[] = "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz";
    static char xml[500];
    int last, end, next, is_read;
    unsigned errors = 0;
    for (end = 1; end < 30; end++) {
        for (next = 1; next < 30; next++) {
            last = end + 2 + next;
            /* End of an entered element */
            sprintf(xml, "<r><%.*s><%.*s/></%.*s><%.*s>y</%.*s></r>%80s", end, letters, last, letters, end, letters, next, letters, next, letters, "");
            errors += !(!start(xml) && next_is("r") && !tfsxml_enter(&seq_p)
                && !tfsxml_next(&seq_p, &seq_n) && seq_n.len == (unsigned)end && !tfsxml_enter(&seq_p)
                && !tfsxml_next(&seq_p, &seq_n) && seq_n.len == (unsigned)last
                && tfsxml_next(&seq_p, &seq_n) == -1 && seq_n.len == (unsigned)end
                && !tfsxml_next(&seq_p, &seq_n) && seq_n.len == (unsigned)next && value_is("y") && tfsxml_next(&seq_p, &seq_n) == -1);
            /* End of an element which is not entered, malformed: not the name of the start tag. Its value is followed by a sub-element or not */
            for (is_read = 0; is_read < 4; is_read++) {
                sprintf(xml, "<r><%.*s>x%s</%.*s><%.*s>y</%.*s></r>%80s", last, letters, is_read < 2 ? "" : "<i>z</i>", end, letters, next, letters, next, letters, "");
                errors += !(!start(xml) && next_is("r") && !tfsxml_enter(&seq_p)
                    && !tfsxml_next(&seq_p, &seq_n) && seq_n.len == (unsigned)last && (!(is_read & 1) || value_is("x"))
                    && !tfsxml_next(&seq_p, &seq_n) && seq_n.len == (unsigned)next && value_is("y") && tfsxml_next(&seq_p, &seq_n) == -1);
            }
        }
    }
    CHECK(!errors);
}

/* Element with its value read, then its end tag, spaces and another tag, with names of these lengths. The content is truncated at each place, in a buffer with
 * the exact size, so a read outside of it is detected by the sanitizers */
static int last_bytes_are_right(int name, int spaces, int next, int is_end, const char* after) {
    static const char letters[] = "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz";
    static char xml[400];
    const int size = is_end
        ? sprintf(xml, "<%.*s><%.*s>x</%.*s>%*s</%.*s%s>", next, letters, name, letters, name, letters, spaces, "", next, letters, after)
        : sprintf(xml, "<r><%.*s>x</%.*s>%*s<%.*s%s>y</%.*s></r>", name, letters, name, letters, spaces, "", next, letters, after, next, letters);
    const int value = (int)(strstr(xml, ">x<") - xml) + 1;
    const int place = value + 3 + name + 1 + spaces + 1 + is_end; /* Next name */
    const int end = place + next + (is_end ? (int)strlen(after) + 1 : 0); /* Position after this name, or after the end tag */
    int i, ok = 1;
    for (i = value + 3; ok && i <= size; i++) {
        char* const copy = (char*)malloc((size_t)i);
        const char* content = copy;
        tfsxml_parser p;
        tfsxml_string n, v;
        int result;
        if (!copy) {
            return 0;
        }
        memcpy(copy, xml, (size_t)i);
        ok = !tfsxml_init(&p, copy, i, 0) && !tfsxml_next(&p, &n) && !tfsxml_enter(&p) && !tfsxml_next(&p, &n) && n.len == (unsigned)name
            && !tfsxml_value(&p, &v) && v.buf == copy + value && v.len == 1;
        result = tfsxml_next(&p, &n);
        if (ok && i < end + !is_end) {
            const int consumed = (int)(p.buf - copy);
            ok = result == 1 && !tfsxml_feed(&p, xml + consumed, (unsigned)(size - consumed));
            content = xml;
            result = tfsxml_next(&p, &n);
        }
        ok = ok && result == -is_end && n.buf == content + place && n.len == (unsigned)next && p.buf == content + end;
        free(copy);
    }
    return ok;
}

static void test_last_bytes(void) {
    static const int lengths[] = { 0, 1, 14, 15, 16, 17, 31, 32, 33, 50 };
    int i, j, k, is_end, errors = 0;
    for (i = 1; i < 10; i++) {
        for (j = 0; j < 10; j++) {
            for (k = 1; k < 10; k++) {
                for (is_end = 0; is_end < 2; is_end++) {
                    errors += !last_bytes_are_right(lengths[i], lengths[j], lengths[k], is_end, "");
                    errors += !last_bytes_are_right(lengths[i], lengths[j], lengths[k], is_end, " ");
                }
            }
        }
    }
    CHECK(!errors);
}

/* Functions called by is_same_by_parts() */
enum { step_init, step_next, step_attr, step_value, step_enter, step_text };

static int call_step(tfsxml_parser* q, int step, tfsxml_string* a, tfsxml_string* b, const char* buf, unsigned len) {
    switch (step) {
        case step_init:  return tfsxml_init(q, buf, len, 0);
        case step_next:  return tfsxml_next(q, a);
        case step_attr:  return tfsxml_attr(q, a, b);
        case step_value: return tfsxml_value(q, a);
        case step_enter: return tfsxml_enter(q);
        default:         return tfsxml_text(q, a);
    }
}

/* This content is read by 2 parsers: one has all of it, the other one has only the first bytes, in a buffer with the exact size (so a read outside of it is
 * detected by the sanitizers), and gets more bytes when it needs them. The results must be the same: the codes for the most usual cases are used only if
 * enough bytes are available
 * calls: what is done with each element, 0: attributes then enter, 1: value, or enter for the root, 2: text before it then enter, 3: skipped, or enter for the root */
static int is_same_by_parts(const char* xml, unsigned size, unsigned first, unsigned more, int calls) {
    char* const buffer = (char*)malloc(first);
    const char* begin = buffer; /* Place of the start of the content for the second parser */
    tfsxml_parser p, p2;
    tfsxml_string a, b, a2, b2;
    unsigned given = first, count = 0;
    int step = step_init, level = 0, ok = buffer ? 1 : 0;
    if (buffer) {
        memcpy(buffer, xml, first);
    }
    while (ok) {
        const int result = call_step(&p, step, &a, &b, xml, size);
        int result2;
        while ((result2 = call_step(&p2, step, &a2, &b2, begin, given)) == TFSXML_MORE && given < size) {
            const unsigned place = step == step_init ? 0 : (unsigned)(p2.buf - begin);
            given = more < size - given ? given + more : size;
            begin = xml;
            if (step != step_init) {
                tfsxml_feed(&p2, xml + place, given - place);
            }
        }
        ok = result == result2 && count++ < 4 * size + 10;
        if (result == TFSXML_MORE || (step == step_init && result)) {
            break;
        }
        ok = ok && p.buf - xml == p2.buf - begin;
        if (!result && step != step_init && step != step_enter) {
            ok = ok && a.buf - xml == a2.buf - begin && a.len == a2.len && (step != step_next || tfsxml_type(&a) == tfsxml_type(&a2)) && !((a.flags ^ a2.flags) & TFSXML_ENCODED)
                && (step != step_attr || (b.buf - xml == b2.buf - begin && b.len == b2.len && !((b.flags ^ b2.flags) & TFSXML_ENCODED)));
        }
        if (step == step_next) {
            if (result) {
                ok = ok && !a.buf == !a2.buf && (!a.buf || (a.buf - xml == a2.buf - begin && a.len == a2.len)); /* Name in the end tag */
                if (!level--) {
                    break;
                }
            }
            else if (tfsxml_type(&a) == TFSXML_ELEMENT && (!(calls & 1) || !level || calls == 1)) {
                step = !calls ? step_attr : (calls == 1 && level ? step_value : step_enter);
                continue;
            }
        }
        else if (step == step_attr) {
            step = result ? step_enter : step_attr;
            continue;
        }
        else if (step == step_enter) {
            level += !result;
        }
        step = calls == 2 && step != step_text ? step_text : step_next;
    }
    free(buffer);
    return ok;
}

/* All the contents, valid or not, with one of these starts then 4 of these parts */
static void test_all_short_contents(void) {
    static const char* const starts[] = { "", "<a", "<a>", "<a b='c'", "<a><b>", "<a><b>c</b" };
    static const char* const parts[] = { "<", ">", "/", "d", " ", "\n", "=", "\"", "'", "&", "!", "\x01", "<e>", "</b>" };
    const unsigned count = sizeof(parts) / sizeof(parts[0]);
    unsigned start_index, i, errors = 0;
    for (start_index = 0; start_index < sizeof(starts) / sizeof(starts[0]); start_index++) {
        for (i = 0; i < count * count * count * count; i++) {
            char xml[120];
            unsigned len, j, x = i;
            strcpy(xml, starts[start_index]);
            for (j = 0; j < 4; j++, x /= count) {
                strcat(xml, parts[x % count]);
            }
            len = (unsigned)strlen(xml);
            memset(xml + len, ' ', 64); /* So the codes for the most usual cases are used */
            for (j = 0; j < 4; j++) {
                errors += !is_same_by_parts(xml, len + 64, 1, 1, (int)j);
            }
        }
    }
    CHECK(!errors);
}

/* Content cut at each place */
static void test_truncated(void) {
    static const char* const contents[] = {
        "<a>_<b_c=\"d\"_e='f'_>g</b>_<c_/>_<d>e_</d_>_<e>f&lt;_</e>_</a>",
        "<a>_<abcdefghijklmnopqrstuvwxyz_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz_=_\"_\">_g_</abcdefghijklmnopqrstuvwxyz>_<!-- _ -->_<b_abcdefghijklmnopqrstuvwxyzabcde=\"c\">_</b>_</a>"
    };
    static const char* const lines[] = { "", "\n", "\r\n", "\t" };
    unsigned content, line, spaces, first, i, errors = 0;
    for (content = 0; content < sizeof(contents) / sizeof(contents[0]); content++) {
        for (line = 0; line < sizeof(lines) / sizeof(lines[0]); line++) {
            for (spaces = line ? 0 : 1; spaces < 40; spaces++) {
                char xml[1000];
                unsigned size = 0;
                for (i = 0; contents[content][i]; i++) {
                    if (contents[content][i] == '_') {
                        size += (unsigned)sprintf(xml + size, "%s%*s", lines[line], (int)spaces, "");
                    }
                    else {
                        xml[size++] = contents[content][i];
                    }
                }
                for (first = 1; first <= size; first++) {
                    errors += !is_same_by_parts(xml, size, first, size, (int)(first + spaces) & 3);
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

/* Length of the last part, it is the one of the content only if this content is provided at once */
static void big_append(void* s, const char* buf, size_t len) {
    (void)buf;
    *(size_t*)s = len;
}

/* In chunks of 1 MiB, also with a 32-bit program: what is not read is skipped, and the parts not yet consumed are always short. Return the count of failures */
int test_big_chunks(void) {
    static const char* const contents[][2] = {
        { "<a><b>", "</b></a><c d='e'/>" },
        { "<a b='", "'/><c d='e'/>" },
        { "<a><!--", "--></a><c d='e'/>" },
        { "<a><![CDATA[", "]]></a><c d='e'/>" }
    };
    const size_t size = (size_t)1 << 20;
    char* const buf = (char*)malloc(size);
    tfsxml_parser p;
    tfsxml_string n, v;
    unsigned content;
    failures = 0;
    CHECK(buf);
    for (content = 0; buf && content < sizeof(contents) / sizeof(contents[0]); content++) {
        const char* const end = contents[content][1];
        unsigned chunks = 0;
        int result;
        memset(buf, 'x', size);
        CHECK(!tfsxml_init(&p, contents[content][0], strlen(contents[content][0]), 0) && !tfsxml_next(&p, &n) && tfsxml_equal(n, "a"));
        while ((result = tfsxml_next(&p, &n)) == TFSXML_MORE && p.len < 100 && ++chunks <= 4097) {
            memset(buf, 'x', 100);
            memcpy(buf, p.buf, p.len);
            if (chunks == 4097) {
                memcpy(buf + size - strlen(end), end, strlen(end));
            }
            CHECK(!tfsxml_feed(&p, buf, size));
        }
        CHECK(chunks == 4097 && !result && tfsxml_equal(n, "c") && !tfsxml_attr(&p, &n, &v) && tfsxml_equal(n, "d") && tfsxml_equal(v, "e"));
    }
    free(buf);
    return failures;
}

/* Return the count of failures, -1 if it is not possible (32-bit program or not enough memory) */
int test_big(void) {
    const size_t size = ((size_t)1 << 16 << 16) + 1000; /* 1000 in a 32-bit program */
    char* const buf = size > 1000 ? (char*)calloc(size, 1) : NULL;
    tfsxml_parser p;
    tfsxml_string n, v = { NULL, 0, 0 };
    char small[8];
    size_t len, decoded = 0;
    if (!buf) {
        return -1;
    }
    failures = 0;

    /* Text, the data is cut at its start, then just before its end */
    len = big_content(buf, size, "<a>", "&amp;</a><b/>");
    CHECK(!tfsxml_init(&p, buf, 200, 0) && !tfsxml_next(&p, &n) && tfsxml_value(&p, &v) == TFSXML_MORE);
    CHECK(!tfsxml_feed(&p, p.buf, (size_t)(buf + size - 10 - p.buf)) && tfsxml_value(&p, &v) == TFSXML_MORE);
    CHECK(!tfsxml_feed(&p, p.buf, (size_t)(buf + size - p.buf)) && !tfsxml_value(&p, &v) && v.buf == buf + 3 && v.len == len + 5);
    CHECK(!tfsxml_next(&p, &n) && tfsxml_equal(n, "b"));
    CHECK((v.flags & TFSXML_ENCODED) && tfsxml_decode_buffer(small, sizeof(small), &v) == len + 1 && !small[7]);
    v.flags &= ~TFSXML_ENCODED;
    tfsxml_decode(&decoded, &v, big_append);
    CHECK(decoded == len + 5);

    /* Attribute */
    len = big_content(buf, size, "<a b=\"", "\" c='1'/><d/>");
    CHECK(!tfsxml_init(&p, buf, size, 0) && !tfsxml_next(&p, &n) && !tfsxml_attr(&p, &n, &v) && v.buf == buf + 6 && v.len == len);
    CHECK(!tfsxml_attr(&p, &n, &v) && tfsxml_equal(n, "c") && !tfsxml_next(&p, &n) && tfsxml_equal(n, "d"));

    /* Skipped element */
    big_content(buf, size, "<a><b>", "</b></a><c/>");
    CHECK(!tfsxml_init(&p, buf, size, 0) && !tfsxml_next(&p, &n) && !tfsxml_next(&p, &n) && tfsxml_equal(n, "c"));

    free(buf);
    return failures;
}

int test_api(void) {
    failures = 0;
    test_init();
    test_strcmp();
    test_strncmp();
    test_strstr();
    test_names();
    test_decode();
    test_sequences();
    test_long_items();
    test_conversions();
    test_depth();
    test_finish();
    test_long_contents();
    test_mixed_contents();
    test_truncated_texts();
    test_ends();
    test_lengths();
    test_end_tags();
    test_last_bytes();
    test_all_short_contents();
    test_truncated();
    test_skip();
    return failures;
}

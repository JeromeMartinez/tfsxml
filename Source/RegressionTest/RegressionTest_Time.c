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
 * Time complexity test
 *
 * Contents made of a pattern repeated a lot of times are parsed with an
 * increasing size, the time must increase as the size does. It detects
 * quadratic time (e.g. a search until the end of the content done again for
 * each pattern), not a small slowdown (see RegressionTest_Speed.c for that).
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest.h"
#include "tfsjson/tfsjson.h"
#include "tfsxml/tfsxml.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Sizes of the content: TIME_SIZE_MIN, then multiplied by TIME_SIZE_FACTOR until TIME_SIZE_MAX */
#define TIME_SIZE_MIN    (64 * 1024)
#define TIME_SIZE_MAX    (1024 * 1024)
#define TIME_SIZE_FACTOR 4

/* Maximum ratio of the times of 2 successive sizes: 4 is expected if linear, 16 if quadratic */
#define TIME_RATIO_MAX   10

/* Times lower than this one (in seconds) are considered as being this one, they are not accurate enough */
#define TIME_FLOOR       0.005

/* Count of measures (the lowest time is kept) before considering that there is an issue */
#define TIME_MEASURES    5

/** -------------------------------------------------------------------------
        Contents
------------------------------------------------------------------------- **/

typedef struct time_pattern {
    const char* name;
    const char* begin;
    const char* repeated;
    const char* middle;
    const char* repeated_after; /* same count as repeated */
    const char* end;
    int         chunks;         /* also with data in chunks */
} time_pattern;

static const time_pattern time_patterns[] = {
    /* Elements */
    { "empty elements",              "<r>", "<a/>", "", "", "</r>", 1 },
    { "elements with value",         "<r>", "<a>b</a>", "", "", "</r>", 1 },
    { "nested elements",             "", "<a>", "", "</a>", "", 1 },
    { "nested elements in skipped",  "<r><s>", "<a b='c'>", "", "</a>", "</s></r>", 1 },
    { "start tags only",             "", "<a>", "", "", "", 1 },
    { "end tags only",               "<r/>", "</a>", "", "", "", 1 },
    { "root elements",               "", "<a/>", "", "", "", 1 },
    { "long name",                   "<r><", "a", "", "", "/></r>", 1 },
    { "< only",                      "<r>", "<", "", "", "", 1 },
    { "incomplete end tags",         "<r>", "</", "", "", "", 1 },
    { "incomplete declarations",     "<r>", "<!", "", "", "", 1 },

    /* Attributes */
    { "attributes",                  "<r ", "a=\"b\" ", "", "", "/>", 1 },
    { "attributes without value",    "<r ", "a ", "", "", "/>", 1 },
    { "attributes without quotes",   "<r ", "a=b ", "", "", "/>", 1 },
    { "attributes without end",      "<r ", "a=\"b\" ", "", "", "", 1 },
    { "quotes",                      "<r ", "a=\"'", "", "", "", 1 },
    { "spaces in tag",               "<r", " ", "", "", "/>", 1 },
    { "slashes in tag",              "<r", "/", "", "", ">", 1 },
    { "long attribute value",        "<r a=\"", "b", "", "", "\"/>", 1 },
    { "= in tag",                    "<r ", "=", "", "", "/>", 1 },
    { "long name in skipped",        "<r><s><", "a", "", "", "/></s></r>", 1 },
    { "long attribute name",         "<r ", "a", "", "", "='b'/>", 1 },
    { "long attribute name and value", "<r ", "a", "='", "b", "'/>", 1 },
    { "spaces before =",             "<r a", " ", "", "", "='b'/>", 1 },
    { "spaces after =",              "<r a=", " ", "", "", "'b'/>", 1 },
    { "long value without quotes",   "<r a=", "b", "", "", "/>", 1 },
    { "junk after slash",            "<r/", "a='", "", "", ">", 1 },
    { "slashes in skipped",          "<r><s><a", "/", "", "", "></s></r>", 1 },
    { "long end tag",                "<r></r", " ", "", "", ">", 1 },

    /* Entities */
    { "entities in attribute",       "<r a=\"", "&amp;", "", "", "\"/>", 1 },
    { "& in attribute",              "<r a=\"", "&", "", "", "\"/>", 1 },
    { "names without ; in attribute", "<r a=\"", "&amp", "", "", "\"/>", 1 },
    { "entities in value",           "<r>", "&lt;", "", "", "</r>", 1 },
    { "& in value",                  "<r>", "&", "", "", "</r>", 1 },
    { "&# in value",                 "<r>", "&#", "", "", "</r>", 1 },
    { "long reference",              "<r>&#", "0", "", "", ";</r>", 1 },
    { "long reference without end",  "<r>&", "a", "", "", "</r>", 1 },

    /* CDATA */
    { "CDATA",                       "<r>", "<![CDATA[a]]>", "", "", "</r>", 1 },
    { "CDATA between elements",      "<r>", "<![CDATA[a]]><a/>", "", "", "</r>", 1 },
    { "CDATA without end",           "<r>", "<![CDATA[", "", "", "", 1 },
    { "CDATA start in CDATA",        "<r>", "<![CDATA[", "", "", "]]></r>", 1 },
    { "CDATA start in attribute",    "<r a=\"&amp;", "<![CDATA[", "", "", "\"/>", 1 },
    { "CDATA start and > in attribute", "<r a=\"&amp;", "<![CDATA[>", "", "", "\"/>", 1 },
    { "> in CDATA",                  "<r><![CDATA[", "]>", "", "", "]]></r>", 1 },
    { "] in CDATA",                  "<r><![CDATA[", "]", "", "", "></r>", 1 },
    { "incomplete CDATA start",      "<r>", "<![CDATA", "", "", "", 1 },

    /* Comments, processing instructions, declarations */
    { "comments",                    "<r>", "<!-- a -->", "", "", "</r>", 1 },
    { "comments without end",        "<r>", "<!--", "", "", "", 1 },
    { "> in comment",                "<r><!--", "->", "", "", "--></r>", 1 },
    { "comments in text",            "<r>", "a<!---->", "", "", "</r>", 1 },
    { "processing instructions",     "<r>", "<?a?>", "", "", "</r>", 1 },
    { "processing instructions without end", "<r>", "<?a>", "", "", "", 1 },
    { "declarations",                "<r>", "<!A>", "", "", "</r>", 1 },
    { "long comment",                "<r><!--", "a", "", "", "--></r>", 1 },
    { "long processing instruction", "<r><?a ", "a", "", "", "?></r>", 1 },
    { "long declaration",            "<r><!A ", "a", "", "", "></r>", 1 },
    { "DOCTYPE without end",         "", "<!DOCTYPE a [", "", "", "", 1 },
    { "DOCTYPE long name",           "<!DOCTYPE ", "a", "", "", "><r/>", 1 },
    { "DOCTYPE long identifier",     "<!DOCTYPE a SYSTEM \"", ">", "", "", "\"><r/>", 1 },
    { "DOCTYPE spaces after subset", "<!DOCTYPE a []", " ", "", "", "><r/>", 1 },
    { "DOCTYPE declarations",        "<!DOCTYPE a [", "<!ENTITY a 'b>'>", "", "", "]><r/>", 1 },
    { "DOCTYPE comments",            "<!DOCTYPE a [", "<!-- ' -->", "", "", "]><r/>", 1 },
    { "DOCTYPE long comment",        "<!DOCTYPE a [<!--", "]>", "", "", "-->]><r/>", 1 },
    { "DOCTYPE long value",          "<!DOCTYPE a [<!ENTITY a \"", "]>", "", "", "\">]><r/>", 1 },
    { "DOCTYPE long processing instruction", "<!DOCTYPE a [<?", "]>", "", "", "?>]><r/>", 1 },

    /* Text */
    { "text",                        "<r>", "a", "", "", "</r>", 1 },
    { "text without end",            "<r>", "a", "", "", "", 1 },
    { "mixed content",               "<r>", "a<b/>", "", "", "</r>", 1 },
    { "> in text",                   "<r>", ">", "", "", "</r>", 1 },
    { "spaces before the content",   "", " ", "", "", "<r/>", 1 }
};
#define TIME_PATTERN_COUNT (sizeof(time_patterns) / sizeof(time_patterns[0]))

static const time_pattern time_json_patterns[] = {
    /* Structure */
    { "items",                       "[", "1,", "", "", "1]", 1 },
    { "members",                     "{", "\"a\":1,", "", "", "\"a\":1}", 1 },
    { "objects",                     "[", "{\"a\":[]},", "", "", "1]", 1 },
    { "nested arrays",               "", "[", "", "]", "", 1 },
    { "nested objects",              "", "{\"a\":", "1", "}", "", 1 },
    { "nested arrays in skipped",    "[[", "[", "", "]", "]]", 1 },
    { "start of arrays only",        "", "[", "", "", "", 1 },
    { "root values",                 "", "[1]\n", "", "", "", 1 },
    { "end of arrays only",          "[]", "]", "", "", "", 1 },
    { "commas only",                 "[", ",", "", "", "", 1 },
    { "commas after an item",        "[1", ",", "", "", "", 1 },
    { "colons only",                 "[", ":", "", "", "", 1 },
    { "strings without comma",       "[", "\"a\"", "", "", "]", 1 },

    /* Whitespaces */
    { "spaces before the content",   "", " ", "", "", "1", 1 },
    { "spaces in array",             "[", " ", "", "", "]", 1 },
    { "spaces after an item",        "[1", " ", "", "", "]", 1 },
    { "spaces after a comma",        "[1,", " ", "", "", "1]", 1 },
    { "spaces before a colon",       "{\"a\"", " ", "", "", ":1}", 1 },
    { "spaces after a colon",        "{\"a\":", " ", "", "", "1}", 1 },

    /* Strings, numbers */
    { "strings",                     "[", "\"a\",", "", "", "1]", 1 },
    { "long string",                 "[\"", "a", "", "", "\"]", 1 },
    { "long string without end",     "[\"", "a", "", "", "", 1 },
    { "long name",                   "{\"", "a", "", "", "\":1}", 1 },
    { "long name and spaces",        "{\"", "a", "\"", " ", ":1}", 1 },
    { "long string, type of level not known", "[[[[[[[1]]]]]],\"", "a", "", "", "\"]", 1 },
    { "long name with escaped quotes", "{\"", "\\\"", "", "", "\":1}", 1 },
    { "long skipped number",         "[[", "1", "", "", "]]", 1 },
    { "long number",                 "[", "1", "", "", "]", 1 },
    { "escaped quotes",              "[\"", "\\\"", "", "", "\"]", 1 },
    { "long skipped string",         "[[\"", "a", "", "", "\"]]", 1 },
    { "escape sequences",            "[\"", "\\n", "", "", "\"]", 1 },
    { "invalid escape sequences",    "[\"", "\\u", "", "", "\"]", 1 },
    { "surrogates",                  "[\"", "\\uD83D", "", "", "\"]", 1 },
    { "backslashes without end",     "[\"", "\\", "", "", "", 1 }
};
#define TIME_JSON_PATTERN_COUNT (sizeof(time_json_patterns) / sizeof(time_json_patterns[0]))

static void time_content(trace* t, const time_pattern* pattern, size_t size) {
    const size_t count = size / (strlen(pattern->repeated) + strlen(pattern->repeated_after));
    size_t i;
    t->len = 0;
    trace_puts(t, pattern->begin);
    for (i = 0; i < count; i++) {
        trace_puts(t, pattern->repeated);
    }
    trace_puts(t, pattern->middle);
    if (*pattern->repeated_after) {
        for (i = 0; i < count; i++) {
            trace_puts(t, pattern->repeated_after);
        }
    }
    trace_puts(t, pattern->end);
}

/** -------------------------------------------------------------------------
        Walker
------------------------------------------------------------------------- **/

enum time_mode {
    time_tree,  /* text, next, attributes, enter all elements, all strings are decoded */
    time_value, /* next, value of all elements, values are decoded */
    time_skip,  /* next, only the root elements are entered */
    time_leave, /* next, enter the first elements, then leave */
    time_mode_max
};
static const char* const time_mode_names[time_mode_max] = {
    "tree",
    "value",
    "skip",
    "leave"
};

typedef struct time_walker {
    tfsxml_parser p;
    const char*   data;
    size_t        size;
    size_t        exposed;
    size_t        chunk;
    unsigned long count; /* The results are used, so calls are not removed by the compiler */
} time_walker;

static void time_append(void* s, const char* buf, unsigned len) {
    *(unsigned long*)s += len ? len + (unsigned char)buf[0] : 0;
}

/* The whole content is in memory, more data is only a bigger length */
static int time_refill(time_walker* w) {
    size_t add = w->size - w->exposed;
    if (add > w->chunk) {
        add = w->chunk;
    }
    w->exposed += add;
    w->p.len += (unsigned)add;
    return add != 0;
}

#define TIME_CALL(RESULT, CALL) \
    do { \
        RESULT = CALL; \
    } while (RESULT == 1 && time_refill(w))

static void time_walk(time_walker* w, int mode) {
    unsigned long depth = 0;
    int result;
    for (;;) {
        tfsxml_string n, v;
        if (mode == time_tree) {
            TIME_CALL(result, tfsxml_text(&w->p, &v));
            if (!result) {
                tfsxml_decode(&w->count, &v, time_append);
            }
        }
        TIME_CALL(result, tfsxml_next(&w->p, &n));
        if (result > 0) {
            return;
        }
        w->count++;
        if (result) {
            if (depth) {
                depth--;
            }
            continue;
        }
        switch (mode) {
            case time_tree:
                for (;;) {
                    TIME_CALL(result, tfsxml_attr(&w->p, &n, &v));
                    if (result) {
                        break;
                    }
                    tfsxml_decode(&w->count, &v, time_append);
                }
                break;
            case time_value:
                TIME_CALL(result, tfsxml_value(&w->p, &v));
                if (!result) {
                    tfsxml_decode(&w->count, &v, time_append);
                }
                break;
            case time_leave:
                if (depth >= 2) {
                    TIME_CALL(result, tfsxml_leave(&w->p));
                    if (!result) {
                        depth--;
                    }
                }
                break;
            default:;
        }
        if (result > 0) {
            return;
        }
        if (mode == time_tree || (mode == time_leave && depth < 2) || !depth) {
            TIME_CALL(result, tfsxml_enter(&w->p));
            if (result > 0) {
                return;
            }
            if (!result) {
                depth++;
            }
        }
    }
}

/* Same with the tfsjson API */
static void time_json_walk(tfsjson_parser* p, time_walker* w, int mode) {
    unsigned long depth = 0;
    int result;
    #define TIME_JSON_CALL(RESULT, CALL) \
        do { \
            w->p.len = 0; \
            RESULT = CALL; \
        } while (RESULT == 1 && time_refill(w) && (p->len += w->p.len, 1))
    for (;;) {
        tfsjson_string n, v;
        TIME_JSON_CALL(result, tfsjson_next(p, &n));
        if (result > 0) {
            return;
        }
        w->count++;
        if (result) {
            if (!n.buf) {
                return; /* Refused */
            }
            if (depth) {
                depth--;
            }
            continue;
        }
        tfsjson_decode(&w->count, &n, time_append);
        if (mode == time_tree || mode == time_value) {
            TIME_JSON_CALL(result, tfsjson_value(p, &v));
            if (!result) {
                tfsjson_decode(&w->count, &v, time_append);
            }
        }
        else if (mode == time_leave && depth >= 2) {
            TIME_JSON_CALL(result, tfsjson_leave(p));
            if (!result) {
                depth--;
            }
        }
        if (result > 0) {
            return;
        }
        if ((mode == time_tree || (mode == time_leave && depth < 2) || !depth) && !tfsjson_enter(p)) {
            depth++;
        }
    }
}

static unsigned long time_sink;

/* CPU time, so other programs running at the same time have a limited impact */
static double time_measure(const trace* content, int is_json, int mode, size_t chunk) {
    time_walker w;
    const clock_t start = clock();
    memset(&w, 0, sizeof(w));
    w.data = content->buf;
    w.size = content->len;
    w.exposed = w.size;
    w.chunk = chunk;
    if (is_json) {
        tfsjson_parser p;
        if (!tfsjson_init(&p, w.data, (unsigned)w.size, 0)) {
            if (chunk && p.len > chunk) {
                w.exposed -= p.len - chunk;
                p.len = (unsigned)chunk;
            }
            time_json_walk(&p, &w, mode);
        }
    }
    else if (!tfsxml_init(&w.p, w.data, (unsigned)w.size, 0)) {
        if (chunk && w.p.len > chunk) {
            w.exposed -= w.p.len - chunk;
            w.p.len = (unsigned)chunk;
        }
        time_walk(&w, mode);
    }
    time_sink += w.count;
    return (double)(clock() - start) / CLOCKS_PER_SEC;
}

/** -------------------------------------------------------------------------
        Main
------------------------------------------------------------------------- **/

static double time_max(double a, double b) {
    return a > b ? a : b;
}

static int time_check(const time_pattern* pattern, trace* contents, int is_json, int mode, size_t chunk) {
    double previous = time_measure(&contents[0], is_json, mode, chunk);
    int i;
    for (i = 1; contents[i].len; i++) {
        double current = time_measure(&contents[i], is_json, mode, chunk);
        int j;
        for (j = 1; j < TIME_MEASURES && current > TIME_RATIO_MAX * time_max(previous, TIME_FLOOR); j++) {
            /* The machine may be busy, trying again */
            const double again = time_measure(&contents[i], is_json, mode, chunk);
            if (again < current) {
                current = again;
            }
        }
        if (current > TIME_RATIO_MAX * time_max(previous, TIME_FLOOR)) {
            printf("FAILED: time is not linear, %s%s, %s%s: %.1f ms for %lu bytes, %.1f ms for %lu bytes\n",
                   is_json ? "JSON " : "", pattern->name, time_mode_names[mode], chunk ? ", data in chunks" : "",
                   previous * 1000, (unsigned long)contents[i - 1].len, current * 1000, (unsigned long)contents[i].len);
            fflush(stdout);
            return 1;
        }
        previous = current;
    }
    return 0;
}

static int time_test_patterns(const time_pattern* patterns, size_t pattern_count, int is_json) {
    trace contents[16];
    size_t p, size;
    int failures = 0, count, i, mode;
    for (p = 0; p < pattern_count; p++) {
        const time_pattern* pattern = &patterns[p];
        count = 0;
        for (size = TIME_SIZE_MIN; size <= TIME_SIZE_MAX; size *= TIME_SIZE_FACTOR) {
            trace_init(&contents[count]);
            time_content(&contents[count++], pattern, size);
        }
        trace_init(&contents[count]); /* End of the list */
        for (mode = 0; mode < time_mode_max; mode++) {
            failures += time_check(pattern, contents, is_json, mode, 0);
            if (pattern->chunks) {
                failures += time_check(pattern, contents, is_json, mode, 256);
            }
        }
        for (i = 0; i < count; i++) {
            trace_free(&contents[i]);
        }
    }
    return failures;
}

int test_time(void) {
    return time_test_patterns(time_patterns, TIME_PATTERN_COUNT, 0)
         + time_test_patterns(time_json_patterns, TIME_JSON_PATTERN_COUNT, 1);
}

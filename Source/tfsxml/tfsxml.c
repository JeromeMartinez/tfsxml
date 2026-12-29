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

#include "tfsxml.h"
#ifndef TFSXML_NO_LIBC
    #include <string.h>
#endif
#ifndef NULL
    #ifdef __cplusplus
        #define NULL 0
    #else
        #define NULL ((void *)0)
    #endif
#endif

/*
 * priv flags:
 * bit 0: inside an element header (attributes not all parsed)
 * bit 1: the last element has a content which is not yet entered nor skipped
 * bit 2: the skip of content to do or to resume is the one of tfsxml_leave (else it is the one of the last element)
 * bits 3-7: count of entered elements, the maximum value means unknown (too many elements entered)
 * bits 8-12: what is in progress (enum tfsxml_state)
 * bits 13+: count of levels of a skip of content to do or to resume,
 *           or position to resume from (count of blocks of TFSXML_BLOCK bytes after priv->buf) if the state is a "resume" one
 */
#define TFSXML_HEADER    1u
#define TFSXML_OPEN      2u
#define TFSXML_LEAVING   4u
#define TFSXML_DEPTH_ONE 8u
#define TFSXML_DEPTH_MAX 0xF8u
#define TFSXML_STATE     8
#define TFSXML_STATE_MAX 0x1F00u
#define TFSXML_LEVEL     13
#define TFSXML_LEVEL_MAX 0x7FFFFu
#ifndef TFSXML_BLOCK
    #define TFSXML_BLOCK 4096u /* Items longer than TFSXML_LEVEL_MAX blocks (2 GiB) are resumed from this limit */
#endif

enum tfsxml_state {
    tfsxml_state_none,

    /* Skip: the start of the item is already consumed */
    tfsxml_state_comment,
    tfsxml_state_cdata,
    tfsxml_state_pi,
    tfsxml_state_markup,            /* other markup ended by ">", if it is an end tag it is already removed from the count of levels */
    tfsxml_state_word,              /* element name, or attribute value without quotes */
    tfsxml_state_equal,             /* between "=" and the attribute value */
    tfsxml_state_quote,             /* attribute value between " */
    tfsxml_state_apos,              /* attribute value between ' */
    tfsxml_state_header,            /* other places in the header, attribute names included */

    /* Item returned to the caller, so nothing is consumed: resume of the search of its end */
    tfsxml_state_resume_text,       /* tfsxml_text, tfsxml_value */
    tfsxml_state_resume_cdata,      /* same, in a CDATA section */
    tfsxml_state_resume_markup,     /* tfsxml_next (element name, comment...) */
    tfsxml_state_resume_doctype,    /* tfsxml_next, in a DOCTYPE before its internal subset */
    tfsxml_state_resume_doctype_quote,
    tfsxml_state_resume_doctype_apos,
    tfsxml_state_resume_doctype_end, /* same, after its internal subset */
    tfsxml_state_resume_subset,     /* tfsxml_next, in the internal subset of a DOCTYPE */
    tfsxml_state_resume_subset_quote,
    tfsxml_state_resume_subset_apos,
    tfsxml_state_resume_subset_comment,
    tfsxml_state_resume_subset_pi,
    tfsxml_state_resume_attr_name,  /* tfsxml_attr */
    tfsxml_state_resume_attr_space, /* same, after the name */
    tfsxml_state_resume_attr_equal, /* same, after "=" */
    tfsxml_state_resume_attr_word,  /* same, in a value without quotes */
    tfsxml_state_resume_attr_quote,
    tfsxml_state_resume_attr_apos
};

/*
 * attribute / value flags:
 * bit 0: must be decoded
 * bit 1: it is an attribute value, it has no CDATA section
 */
#define TFSXML_DECODE 1u
#define TFSXML_NO_CDATA 2u

#define tfsxml_is_space(c) ((c) == ' ' || (c) == '\n' || (c) == '\t' || (c) == '\r')

/* Characters ending names are all lower than "?", most of name characters are not */
#define tfsxml_is_name_end(c) ((unsigned char)(c) < '?' && (tfsxml_is_space(c) || (c) == '/' || (c) == '>'))
#define tfsxml_is_attr_name_end(c) ((unsigned char)(c) < '?' && (tfsxml_is_space(c) || (c) == '/' || (c) == '>' || (c) == '='))

/** -------------------------------------------------------------------------
        Scan helpers
------------------------------------------------------------------------- **/

/* Functions used only when data is missing must not slow down the other ones */
#if defined(__GNUC__)
    #define TFSXML_NOINLINE __attribute__((noinline, cold))
    #define TFSXML_INLINE __inline__ __attribute__((always_inline))
#elif defined(_MSC_VER)
    #define TFSXML_NOINLINE __declspec(noinline)
    #define TFSXML_INLINE __forceinline
#else
    #define TFSXML_NOINLINE
    #define TFSXML_INLINE
#endif

/* First c in [p, end), NULL if not found
 * Searched characters are often near, the first bytes are tested before calling memchr() (faster for long content only) */
#ifndef TFSXML_NEAR
    #define TFSXML_NEAR 16
#endif
static const char* tfsxml_find(const char* p, const char* end, char c) {
#ifndef TFSXML_NO_LIBC
    const char* near_end = end - p > TFSXML_NEAR ? p + TFSXML_NEAR : end;
    for (; p < near_end; p++) {
        if (*p == c) {
            return p;
        }
    }
    return p < end ? (const char*)memchr(p, c, (size_t)(end - p)) : NULL;
#else
    for (; p < end; p++) {
        if (*p == c) {
            return p;
        }
    }
    return NULL;
#endif
}

/* First ">" preceded by count c ("]]>", "-->" or "?>") in [p, end), NULL if not found */
static const char* tfsxml_find_end(const char* p, const char* end, char c, int count) {
    const char* start = p;
    for (;;) {
        const char* q = tfsxml_find(p, end, '>');
        if (!q || (q - start >= count && q[-1] == c && (count == 1 || q[-2] == c))) {
            return q;
        }
        p = q + 1;
    }
}

/* Same functions for the code used only when data is missing, so they are still inlined in the other code */
static TFSXML_NOINLINE const char* tfsxml_find_cold(const char* p, const char* end, char c) {
    return tfsxml_find(p, end, c);
}
static TFSXML_NOINLINE const char* tfsxml_find_end_cold(const char* p, const char* end, char c, int count) {
    return tfsxml_find_end(p, end, c, count);
}

/* End of an element name */
static const char* tfsxml_find_name_end(const char* p, const char* end) {
    while (p < end && !tfsxml_is_name_end(*p)) {
        p++;
    }
    return p;
}

/* Type of markup starting with "<" */
enum tfsxml_markup {
    tfsxml_incomplete,  /* not enough data for knowing the type */
    tfsxml_end_tag,     /* </ */
    tfsxml_pi,          /* <? */
    tfsxml_cdata,       /* <![CDATA[ */
    tfsxml_comment,     /* <!-- */
    tfsxml_declaration, /* other <! */
    tfsxml_element      /* other < */
};

static int tfsxml_markup_type(const char* p, const char* end) {
    static const char cdata[] = "<![CDATA[";
    int i;
    if (end - p < 2) {
        return tfsxml_incomplete;
    }
    switch (p[1]) {
        case '/': return tfsxml_end_tag;
        case '?': return tfsxml_pi;
        case '!': break;
        default: return tfsxml_element;
    }
    if (end - p < 3) {
        return tfsxml_incomplete;
    }
    if (p[2] == '-') {
        if (end - p < 4) {
            return tfsxml_incomplete;
        }
        return p[3] == '-' ? tfsxml_comment : tfsxml_declaration;
    }
    if (p[2] == '[') {
        for (i = 3; i < 9; i++) {
            if (end - p == i) {
                return tfsxml_incomplete;
            }
            if (p[i] != cdata[i]) {
                return tfsxml_declaration;
            }
        }
        return tfsxml_cdata;
    }
    return tfsxml_declaration;
}

/* Position for resuming the search of the end of an item when more data is available */
typedef struct tfsxml_mark {
    const char* begin; /* Start of the item */
    unsigned    block; /* Count of blocks already checked, 0 if none */
    int         state; /* State at the end of these blocks */
} tfsxml_mark;

/* [p, end] is checked: the last block boundary in it (if any) can be used for resuming with this state */
static void tfsxml_mark_set(tfsxml_mark* mark, const char* p, const char* end, int state) {
    unsigned block = (unsigned)(end - mark->begin) / TFSXML_BLOCK;
    if (block > TFSXML_LEVEL_MAX) {
        block = TFSXML_LEVEL_MAX;
    }
    if (end >= p && block && block * TFSXML_BLOCK >= (unsigned)(p - mark->begin)) {
        mark->block = block;
        mark->state = state;
    }
}

/* End of a DOCTYPE (after ">"), NULL if not found. p is after "<!DOCTYPE", or the position to resume from
 * Quoted strings, and the internal subset with its comments and processing instructions, may contain ">" */
static const char* tfsxml_doctype_end(const char* p, const char* end, tfsxml_mark* mark, int state) {
    const char* q;
    for (;;) {
        switch (state) {
            case tfsxml_state_resume_doctype:
                q = p;
                while (p < end && *p != '>' && *p != '[' && *p != '"' && *p != '\'') {
                    p++;
                }
                tfsxml_mark_set(mark, q, p, state);
                if (p == end) {
                    return NULL;
                }
                switch (*p++) {
                    case '>': return p;
                    case '[': state = tfsxml_state_resume_subset; break;
                    case '"': state = tfsxml_state_resume_doctype_quote; break;
                    default:  state = tfsxml_state_resume_doctype_apos;
                }
                continue;
            case tfsxml_state_resume_doctype_quote:
            case tfsxml_state_resume_doctype_apos:
                q = tfsxml_find_cold(p, end, state == tfsxml_state_resume_doctype_quote ? '"' : '\'');
                tfsxml_mark_set(mark, p, q ? q : end, state);
                if (!q) {
                    return NULL;
                }
                p = q + 1;
                state = tfsxml_state_resume_doctype;
                continue;
            case tfsxml_state_resume_doctype_end:
                q = tfsxml_find_cold(p, end, '>');
                tfsxml_mark_set(mark, p, q ? q : end, state);
                return q ? q + 1 : NULL;
            case tfsxml_state_resume_subset_quote:
            case tfsxml_state_resume_subset_apos:
                q = tfsxml_find_cold(p, end, state == tfsxml_state_resume_subset_quote ? '"' : '\'');
                tfsxml_mark_set(mark, p, q ? q : end, state);
                if (!q) {
                    return NULL;
                }
                p = q + 1;
                break;
            case tfsxml_state_resume_subset_comment:
            case tfsxml_state_resume_subset_pi:
                q = state == tfsxml_state_resume_subset_pi ? tfsxml_find_end_cold(p, end, '?', 1) : tfsxml_find_end_cold(p, end, '-', 2);
                tfsxml_mark_set(mark, p, (q ? q : end) - 2, state);
                if (!q) {
                    return NULL;
                }
                p = q + 1;
                break;
            default:
                q = p;
                while (p < end && *p != ']' && *p != '<' && *p != '"' && *p != '\'') {
                    p++;
                }
                tfsxml_mark_set(mark, q, p, tfsxml_state_resume_subset);
                if (p == end) {
                    return NULL;
                }
                if (*p == ']') {
                    p++;
                    state = tfsxml_state_resume_doctype_end;
                    continue;
                }
                if (*p != '<') {
                    state = *p == '"' ? tfsxml_state_resume_subset_quote : tfsxml_state_resume_subset_apos;
                    p++;
                    continue;
                }
                switch (tfsxml_markup_type(p, end)) {
                    case tfsxml_incomplete:
                        return NULL;
                    case tfsxml_comment:
                        state = tfsxml_state_resume_subset_comment;
                        p += 4;
                        continue;
                    case tfsxml_pi:
                        state = tfsxml_state_resume_subset_pi;
                        p += 2;
                        continue;
                    default:
                        p++;
                }
        }
        state = tfsxml_state_resume_subset;
    }
}

/* Return 1 if a declaration ("<!") is a DOCTYPE */
static int tfsxml_is_doctype(const char* p, const char* end) {
    static const char doctype[] = "<!DOCTYPE";
    int i;
    for (i = 2; i < 9; i++) {
        if (end - p == i || p[i] != doctype[i]) {
            return 0;
        }
    }
    return 1;
}

/* End of a DOCTYPE from its start */
static TFSXML_NOINLINE const char* tfsxml_doctype_end_whole(const char* p, const char* end) {
    tfsxml_mark mark;
    mark.begin = p;
    mark.block = 0;
    return tfsxml_doctype_end(p + 9, end, &mark, tfsxml_state_resume_doctype);
}

/* End of markup which is not an element (after ">"), NULL if not found */
static const char* tfsxml_markup_end(const char* p, const char* end, int type) {
    switch (type) {
        case tfsxml_cdata:   p = tfsxml_find_end(p + 9, end, ']', 2); break;
        case tfsxml_comment: p = tfsxml_find_end(p + 4, end, '-', 2); break;
        case tfsxml_pi:      p = tfsxml_find_end(p + 2, end, '?', 1); break;
        case tfsxml_declaration:
            if (p[2] == 'D' && tfsxml_is_doctype(p, end)) {
                return tfsxml_doctype_end_whole(p, end);
            }
            /* Fall through */
        default:             p = tfsxml_find(p + 2, end, '>');
    }
    return p ? p + 1 : NULL;
}

/* Same with the position to resume from, mark is updated if the end is not found */
static TFSXML_NOINLINE const char* tfsxml_markup_end_resume(const char* p, const char* end, int type, tfsxml_mark* mark) {
    const char* begin = p;
    if (mark->begin != p) {
        mark->begin = p;
        mark->block = 0;
    }
    if (type == tfsxml_declaration && tfsxml_is_doctype(p, end)) {
        if (mark->block && mark->state >= tfsxml_state_resume_doctype) {
            return tfsxml_doctype_end(p + mark->block * TFSXML_BLOCK, end, mark, mark->state);
        }
        mark->block = 0;
        return tfsxml_doctype_end(p + 9, end, mark, tfsxml_state_resume_doctype);
    }
    p += type == tfsxml_cdata ? 9 : (type == tfsxml_comment ? 4 : 2);
    if (mark->block && begin + mark->block * TFSXML_BLOCK > p) {
        p = begin + mark->block * TFSXML_BLOCK;
    }
    switch (type) {
        case tfsxml_cdata:   p = tfsxml_find_end_cold(p, end, ']', 2); break;
        case tfsxml_comment: p = tfsxml_find_end_cold(p, end, '-', 2); break;
        case tfsxml_pi:      p = tfsxml_find_end_cold(p, end, '?', 1); break;
        default:             p = tfsxml_find_cold(p, end, '>');
    }
    if (!p) {
        tfsxml_mark_set(mark, begin, end - 2, tfsxml_state_resume_markup); /* The last bytes may be the start of the end */
        return NULL;
    }
    return p + 1;
}

/** -------------------------------------------------------------------------
        Parser helpers
------------------------------------------------------------------------- **/

static void tfsxml_move(tfsxml_string* priv, const char* p) {
    priv->len -= (unsigned)(p - priv->buf);
    priv->buf = p;
}

static void tfsxml_set_state(tfsxml_string* priv, int state, unsigned level) {
    if (level > TFSXML_LEVEL_MAX) {
        level = TFSXML_LEVEL_MAX; /* Too many levels */
    }
    priv->flags = (priv->flags & ((1u << TFSXML_STATE) - 1)) | ((unsigned)state << TFSXML_STATE) | (level << TFSXML_LEVEL);
}

/* Get and remove the position to resume from, only if the state is in [state_min, state_max] and flags are the expected ones
 * (else the caller did not call the same function again, the search is done again from the start of the item) */
static TFSXML_NOINLINE void tfsxml_mark_get(tfsxml_string* priv, tfsxml_mark* mark, int state_min, int state_max, unsigned flags) {
    const int state = (int)((priv->flags & TFSXML_STATE_MAX) >> TFSXML_STATE);
    mark->begin = priv->buf;
    mark->block = 0;
    mark->state = tfsxml_state_none;
    if (state >= tfsxml_state_resume_text) {
        const unsigned block = priv->flags >> TFSXML_LEVEL;
        if (state >= state_min && state <= state_max && (priv->flags & (TFSXML_HEADER | TFSXML_OPEN)) == flags && block <= priv->len / TFSXML_BLOCK) {
            mark->block = block;
            mark->state = state;
        }
        tfsxml_set_state(priv, tfsxml_state_none, 0);
    }
}

static TFSXML_NOINLINE void tfsxml_mark_clear(tfsxml_string* priv) {
    if ((priv->flags & TFSXML_STATE_MAX) >> TFSXML_STATE >= (unsigned)tfsxml_state_resume_text) {
        tfsxml_set_state(priv, tfsxml_state_none, 0);
    }
}

static void tfsxml_mark_save(tfsxml_string* priv, const tfsxml_mark* mark) {
    if (mark->block) {
        tfsxml_set_state(priv, mark->state, mark->block);
    }
}

/* One entered element less, no change if the count is unknown or if there is no entered element (junk end tag) */
static void tfsxml_depth_decrease(tfsxml_string* priv) {
    const unsigned depth = priv->flags & TFSXML_DEPTH_MAX;
    if (depth && depth != TFSXML_DEPTH_MAX) {
        priv->flags -= TFSXML_DEPTH_ONE;
    }
}

/* Next attribute in an element header
 * TFSXML_OPEN in flags is unset when "/" is found, value flags are set only if decode is not 0
 * return 0 if an attribute is found, -1 at the end of the header, 1 if more data is needed (pp and flags not modified) */
static int tfsxml_header_next(const char** pp, const char* end, unsigned* flags, tfsxml_string* n, tfsxml_string* v, int decode) {
    const char* p = *pp;
    unsigned f = *flags;
    for (; p < end; p++) {
        const char c = *p;
        if (c == '>') {
            *pp = p + 1;
            *flags = f;
            return -1;
        }
        if (c == '/') {
            f &= ~TFSXML_OPEN;
            continue;
        }
        if (tfsxml_is_space(c) || !(f & TFSXML_OPEN)) {
            continue; /* Whitespace, or junk after "/" */
        }

        /* Name */
        n->buf = p;
        while (p < end && !tfsxml_is_attr_name_end(*p)) {
            p++;
        }
        n->len = (unsigned)(p - n->buf);
        n->flags = 0;
        while (p < end && tfsxml_is_space(*p)) {
            p++;
        }
        if (p == end) {
            break;
        }
        v->flags = 0;
        if (*p != '=') {
            /* No value */
            v->buf = p;
            v->len = 0;
            *pp = p;
            *flags = f;
            return 0;
        }

        /* Value */
        do {
            p++;
        } while (p < end && tfsxml_is_space(*p));
        if (p == end) {
            break;
        }
        if (*p == '"' || *p == '\'') {
            const char* q = tfsxml_find(p + 1, end, *p);
            v->buf = p + 1;
            if (!q) {
                return 1;
            }
            v->len = (unsigned)(q - v->buf);
            p = q + 1;
        }
        else {
            /* Not quoted */
            v->buf = p;
            while (p < end && !tfsxml_is_name_end(*p)) {
                p++;
            }
            if (p == end) {
                break;
            }
            v->len = (unsigned)(p - v->buf);
        }
        if (decode && tfsxml_find(v->buf, v->buf + v->len, '&')) {
            v->flags = TFSXML_DECODE | TFSXML_NO_CDATA;
        }
        *pp = p;
        *flags = f;
        return 0;
    }
    return 1;
}

/* Resume of the skip of attributes until the end of the header (state is then none) or of the data (state is what must be resumed)
 * All the available data is consumed, TFSXML_OPEN in flags is unset when "/" is found
 * return 0 when done, 1 if more data is needed */
static TFSXML_NOINLINE int tfsxml_skip_header(const char** pp, const char* end, unsigned* flags, int* state) {
    const char* p = *pp;
    int s = *state;
    while (p < end) {
        const char c = *p;
        switch (s) {
            case tfsxml_state_word:
                p = tfsxml_find_name_end(p, end);
                if (p < end) {
                    s = tfsxml_state_header;
                }
                continue;
            case tfsxml_state_equal:
                if (c == '"' || c == '\'') {
                    s = c == '"' ? tfsxml_state_quote : tfsxml_state_apos;
                }
                else if (!tfsxml_is_space(c)) {
                    s = tfsxml_state_word;
                    continue;
                }
                break;
            case tfsxml_state_quote:
            case tfsxml_state_apos:
                p = tfsxml_find_cold(p, end, s == tfsxml_state_quote ? '"' : '\'');
                if (!p) {
                    p = end;
                    continue;
                }
                s = tfsxml_state_header;
                break;
            default:
                s = tfsxml_state_header;
                if (c == '>') {
                    *pp = p + 1;
                    *state = tfsxml_state_none;
                    return 0;
                }
                if (c == '/') {
                    *flags &= ~TFSXML_OPEN;
                }
                else if (c == '=' && (*flags & TFSXML_OPEN)) {
                    s = tfsxml_state_equal;
                }
        }
        p++;
    }
    *pp = p;
    *state = s ? s : (int)tfsxml_state_header;
    return 1;
}

static TFSXML_NOINLINE int tfsxml_leave_header_resume(tfsxml_string* priv) {
    const char* p = priv->buf;
    unsigned flags = priv->flags;
    int state = (int)((flags & TFSXML_STATE_MAX) >> TFSXML_STATE);
    const int result = tfsxml_skip_header(&p, priv->buf + priv->len, &flags, &state);
    tfsxml_move(priv, p);
    priv->flags = flags;
    tfsxml_set_state(priv, state, 0);
    if (!result) {
        priv->flags &= ~TFSXML_HEADER;
    }
    return result;
}

/* Skip the remaining attributes of the current element header */
static int tfsxml_leave_header(tfsxml_string* priv) {
    const char* p = priv->buf;
    unsigned flags = priv->flags;
    tfsxml_string n, v;
    int result;
    if (flags & TFSXML_STATE_MAX) {
        return tfsxml_leave_header_resume(priv);
    }
    do {
        result = tfsxml_header_next(&p, priv->buf + priv->len, &flags, &n, &v, 0);
    } while (!result);
    tfsxml_move(priv, p);
    priv->flags = flags;
    if (result > 0) {
        return tfsxml_leave_header_resume(priv);
    }
    priv->flags &= ~TFSXML_HEADER;
    return 0;
}

/* Skip of the item (element header, comment...) being skipped when data was missing
 * return 0 when done, 1 if more data is needed */
static TFSXML_NOINLINE int tfsxml_skip_item(const char** pp, const char* end, int* state, unsigned* level) {
    const char* p = *pp;
    const char* q;
    if (*state >= tfsxml_state_word) {
        unsigned flags = TFSXML_OPEN;
        const int result = tfsxml_skip_header(pp, end, &flags, state);
        if (!(flags & TFSXML_OPEN)) {
            if (result) {
                *state = tfsxml_state_markup; /* Empty element, only ">" is expected */
            }
        }
        else if (!result) {
            (*level)++;
        }
        return result;
    }
    switch (*state) {
        case tfsxml_state_cdata:   q = tfsxml_find_end_cold(p, end, ']', 2); break;
        case tfsxml_state_comment: q = tfsxml_find_end_cold(p, end, '-', 2); break;
        case tfsxml_state_markup:  q = tfsxml_find_cold(p, end, '>'); break;
        default:                   q = tfsxml_find_end_cold(p, end, '?', 1);
    }
    if (!q) {
        if (*state == tfsxml_state_markup) {
            *pp = end;
        }
        else if (end - p > 2) {
            *pp = end - 2; /* The last bytes may be the start of the end */
        }
        return 1;
    }
    *pp = q + 1;
    *state = tfsxml_state_none;
    return 0;
}

/* Data is missing in the item at p, its start is consumed if possible */
static TFSXML_NOINLINE void tfsxml_skip_item_start(const char** pp, const char* end, int type, int* state, unsigned* level) {
    const char* p = *pp;
    switch (type) {
        case tfsxml_element:
            p++;
            *state = tfsxml_state_word;
            break;
        case tfsxml_cdata:   p += 9; *state = tfsxml_state_cdata; break;
        case tfsxml_comment: p += 4; *state = tfsxml_state_comment; break;
        case tfsxml_pi:      p += 2; *state = tfsxml_state_pi; break;
        case tfsxml_end_tag: p += 2; *state = tfsxml_state_markup; (*level)--; break;
        default:
            if (end - p < 9 || tfsxml_is_doctype(p, end)) {
                return; /* Not expected in an element */
            }
            p += 2;
            *state = tfsxml_state_markup;
    }
    *pp = p;
    tfsxml_skip_item(pp, end, state, level);
}

/* Skip content until the end of level count of elements
 * return 0 when done, 1 if more data is needed (count of levels and state are kept for resuming) */
static int tfsxml_skip(tfsxml_string* priv, unsigned level) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    int state = (int)((priv->flags & TFSXML_STATE_MAX) >> TFSXML_STATE);
    if (state) {
        const int result = tfsxml_skip_item(&p, end, &state, &level);
        if (result || !level) {
            tfsxml_move(priv, p);
            tfsxml_set_state(priv, state, level);
            if (!result) {
                priv->flags &= ~TFSXML_LEAVING;
            }
            return result;
        }
    }
    for (;;) {
        const char* q = tfsxml_find(p, end, '<');
        int type;
        if (!q) {
            p = end;
            break;
        }
        p = q;
        type = tfsxml_markup_type(p, end);
        if (type == tfsxml_element) {
            tfsxml_string n, v;
            unsigned flags = TFSXML_OPEN;
            int result;
            q = tfsxml_find_name_end(p + 1, end);
            do {
                result = tfsxml_header_next(&q, end, &flags, &n, &v, 0);
            } while (!result);
            if (result > 0) {
                tfsxml_skip_item_start(&p, end, type, &state, &level);
                break;
            }
            if (flags & TFSXML_OPEN) {
                level++;
            }
            p = q;
            continue;
        }
        if (type == tfsxml_incomplete) {
            break;
        }
        q = tfsxml_markup_end(p, end, type);
        if (!q) {
            tfsxml_skip_item_start(&p, end, type, &state, &level);
            break;
        }
        p = q;
        if (type == tfsxml_end_tag && !--level) {
            tfsxml_move(priv, p);
            tfsxml_set_state(priv, tfsxml_state_none, 0);
            priv->flags &= ~TFSXML_LEAVING;
            return 0;
        }
    }
    tfsxml_move(priv, p);
    tfsxml_set_state(priv, state, level);
    return 1;
}

/* Same as tfsxml_text_end with the position to resume from, which is saved if the end is not found */
static TFSXML_NOINLINE int tfsxml_text_end_resume(tfsxml_string* priv, tfsxml_mark* mark, const char** pp, unsigned* pflags) {
    const char* begin = priv->buf;
    const char* end = begin + priv->len;
    const char* resumed = begin + mark->block * TFSXML_BLOCK;
    const char* p = resumed;
    int is_cdata = mark->state == tfsxml_state_resume_cdata;
    unsigned flags = is_cdata ? TFSXML_DECODE : 0;
    for (;;) {
        const char* q;
        const char* content = p;
        if (!is_cdata) {
            int type;
            q = tfsxml_find_cold(p, end, '<');
            tfsxml_mark_set(mark, p, q ? q : end, tfsxml_state_resume_text);
            if (!q) {
                break; /* Text may continue after the end of the buffer */
            }
            if (!flags && tfsxml_find_cold(p, q, '&')) {
                flags = TFSXML_DECODE;
            }
            type = tfsxml_markup_type(q, end);
            if (type == tfsxml_incomplete) {
                break;
            }
            if (type != tfsxml_cdata) {
                if (!flags && resumed > begin && (tfsxml_find_cold(begin, resumed, '&') || tfsxml_find_cold(begin, resumed, '<'))) {
                    flags = TFSXML_DECODE;
                }
                *pp = q;
                *pflags = flags;
                return 0;
            }
            flags = TFSXML_DECODE;
            p = q + 1;
            content = q + 9;
        }
        q = tfsxml_find_end_cold(content, end, ']', 2);
        tfsxml_mark_set(mark, p, (q ? q : end) - 2, tfsxml_state_resume_cdata); /* The last bytes may be the start of the end */
        if (!q) {
            break;
        }
        p = q + 1;
        is_cdata = 0;
    }
    tfsxml_mark_save(priv, mark);
    return 1;
}

/* End of the text (CDATA sections included) starting at priv->buf, up to other markup
 * return 0 if the end is found (pp and pflags are set), 1 if more data is needed */
static TFSXML_INLINE int tfsxml_text_end(tfsxml_string* priv, const char** pp, unsigned* pflags) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    unsigned flags = 0;
    tfsxml_mark mark;
    for (;;) {
        const char* q = tfsxml_find(p, end, '<');
        int type;
        if (!q) {
            break; /* Text may continue after the end of the buffer */
        }
        if (!flags && tfsxml_find(p, q, '&')) {
            flags = TFSXML_DECODE;
        }
        p = q;
        type = tfsxml_markup_type(p, end);
        if (type == tfsxml_incomplete) {
            break;
        }
        if (type != tfsxml_cdata) {
            *pp = p;
            *pflags = flags;
            return 0;
        }
        q = tfsxml_markup_end(p, end, type);
        if (!q) {
            break;
        }
        flags = TFSXML_DECODE;
        p = q;
    }
    if (priv->len < TFSXML_BLOCK) {
        return 1; /* Nothing to save */
    }
    mark.begin = priv->buf;
    mark.block = 0;
    mark.state = tfsxml_state_none;
    return tfsxml_text_end_resume(priv, &mark, pp, pflags);
}

/** -------------------------------------------------------------------------
        Splitting of the XML content in blocks
------------------------------------------------------------------------- **/

int tfsxml_init(tfsxml_string* priv, const void* buf, unsigned len, unsigned version) {
    const char* buf_8 = (const char*)buf;

    if (version != 0 || !len) {
        return -1;
    }

    /* BOM detection */
    if (len >= 3
        && (unsigned char)buf_8[0] == 0xEF
        && (unsigned char)buf_8[1] == 0xBB
        && (unsigned char)buf_8[2] == 0xBF) {
        buf_8 += 3;
        len -= 3;
    }

    /* Skip leading whitespaces */
    while (len && tfsxml_is_space(*buf_8)) {
        buf_8++;
        len--;
    }

    /* Start detection */
    if (!len || *buf_8 != '<') {
        return -1;
    }

    /* Init */
    priv->buf = buf_8;
    priv->len = len;
    priv->flags = 0;

    return 0;
}

/* Skip what remains of the previous element (header, content not entered), return 1 if more data is needed */
static int tfsxml_skip_previous(tfsxml_string* priv) {
    if (priv->flags >> TFSXML_STATE && !(priv->flags & TFSXML_HEADER)) {
        /* Skip of the previous element content, to do or to resume */
        return tfsxml_skip(priv, priv->flags >> TFSXML_LEVEL);
    }

    /* Exiting previous element header if needed */
    if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
        return 1;
    }

    /* Skipping previous element content if needed */
    if (priv->flags & TFSXML_OPEN) {
        priv->flags &= ~TFSXML_OPEN;
        return tfsxml_skip(priv, 1);
    }

    return 0;
}

/* Item at priv->buf, not complete at the previous call or in the current buffer
 * return the result of tfsxml_next, or 2 if there is no such item or if it is ignored */
static TFSXML_NOINLINE int tfsxml_next_resume(tfsxml_string* priv, tfsxml_string* n) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    const char* q;
    int type;
    tfsxml_mark mark;

    tfsxml_mark_get(priv, &mark, tfsxml_state_resume_markup, tfsxml_state_resume_subset_pi, 0);
    if (priv->flags & (TFSXML_STATE_MAX | TFSXML_HEADER | TFSXML_OPEN)) {
        return 2; /* A skip is in progress */
    }
    type = tfsxml_markup_type(p, end);
    if (type == tfsxml_incomplete) {
        return 2;
    }
    if (type == tfsxml_element) {
        const char* resumed = p + mark.block * TFSXML_BLOCK;
        q = tfsxml_find_name_end(mark.block ? resumed : p + 1, end);
        if (q == end) {
            tfsxml_mark_set(&mark, p + 1, end, tfsxml_state_resume_markup);
            tfsxml_mark_save(priv, &mark);
            return 1;
        }
        n->buf = p + 1;
        n->len = (unsigned)(q - n->buf);
        n->flags = 0;
        tfsxml_move(priv, q);
        priv->flags |= TFSXML_HEADER | TFSXML_OPEN;
        return 0;
    }
    q = tfsxml_markup_end_resume(p, end, type, &mark);
    if (!q) {
        tfsxml_mark_save(priv, &mark);
        return 1;
    }
    tfsxml_move(priv, q);
    if (type == tfsxml_cdata) {
        return 2;
    }
    if (type == tfsxml_end_tag) {
        n->buf = p + 2;
        n->len = (unsigned)(tfsxml_find_name_end(n->buf, q - 1) - n->buf);
        n->flags = 0;
        tfsxml_depth_decrease(priv);
        return -1;
    }
    n->buf = p + 1;
    n->len = (unsigned)(q - 1 - n->buf);
    n->flags = 0;
    return 0;
}

int tfsxml_next(tfsxml_string* priv, tfsxml_string* n) {
    const char* p;
    const char* end;

    if (priv->flags & TFSXML_STATE_MAX) {
        const int result = tfsxml_next_resume(priv, n);
        if (result != 2) {
            return result;
        }
    }
    if (tfsxml_skip_previous(priv)) {
        return 1;
    }

    p = priv->buf;
    end = p + priv->len;
    for (;;) {
        const char* q = tfsxml_find(p, end, '<');
        int type;
        if (!q) {
            p = end;
            break;
        }
        p = q;
        type = tfsxml_markup_type(p, end);
        if (type == tfsxml_element) {
            q = tfsxml_find_name_end(p + 1, end);
            if (q == end) {
                tfsxml_move(priv, p);
                if (priv->len >= TFSXML_BLOCK) {
                    tfsxml_next_resume(priv, n);
                }
                return 1;
            }
            n->buf = p + 1;
            n->len = (unsigned)(q - n->buf);
            n->flags = 0;
            tfsxml_move(priv, q);
            priv->flags |= TFSXML_HEADER | TFSXML_OPEN;
            return 0;
        }
        if (type == tfsxml_incomplete) {
            break;
        }
        q = tfsxml_markup_end(p, end, type);
        if (!q) {
            tfsxml_move(priv, p);
            if (priv->len >= TFSXML_BLOCK) {
                tfsxml_next_resume(priv, n);
            }
            return 1;
        }
        switch (type) {
            case tfsxml_cdata:
                p = q; /* Ignored */
                continue;
            case tfsxml_end_tag:
                n->buf = p + 2;
                n->len = (unsigned)(tfsxml_find_name_end(n->buf, q - 1) - n->buf);
                n->flags = 0;
                tfsxml_move(priv, q);
                tfsxml_depth_decrease(priv);
                return -1;
            default:
                n->buf = p + 1;
                n->len = (unsigned)(q - 1 - n->buf);
                n->flags = 0;
                tfsxml_move(priv, q);
                return 0;
        }
    }
    tfsxml_move(priv, p);
    return 1;
}

int tfsxml_text(tfsxml_string* priv, tfsxml_string* v) {
    const char* p = priv->buf;
    unsigned flags = 0;
    int result = -1;

    if (priv->flags & TFSXML_STATE_MAX) {
        tfsxml_mark mark;
        tfsxml_mark_get(priv, &mark, tfsxml_state_resume_text, tfsxml_state_resume_cdata, 0);
        if (mark.block) {
            result = tfsxml_text_end_resume(priv, &mark, &p, &flags);
        }
    }
    if (result < 0) {
        if (tfsxml_skip_previous(priv)) {
            return 1;
        }
        result = tfsxml_text_end(priv, &p, &flags);
    }
    if (result) {
        return 1;
    }

    /* Text until next markup, CDATA sections included */
    if (p == priv->buf) {
        return -1;
    }
    v->buf = priv->buf;
    v->len = (unsigned)(p - priv->buf);
    v->flags = flags;
    tfsxml_move(priv, p);
    return 0;
}

/* Return 1 if the attribute is complete, else 0 with the position to resume from. p is its start, or the position to resume from
 * An attribute is complete in the same cases as in tfsxml_header_next */
static int tfsxml_attr_is_complete(const char* p, const char* end, tfsxml_mark* mark, int state) {
    for (;;) {
        const char* q = p;
        switch (state) {
            case tfsxml_state_resume_attr_name:
                while (p < end && !tfsxml_is_attr_name_end(*p)) {
                    p++;
                }
                break;
            case tfsxml_state_resume_attr_space:
            case tfsxml_state_resume_attr_equal:
                while (p < end && tfsxml_is_space(*p)) {
                    p++;
                }
                break;
            case tfsxml_state_resume_attr_word:
                p = tfsxml_find_name_end(p, end);
                break;
            default:
                p = tfsxml_find_cold(p, end, state == tfsxml_state_resume_attr_quote ? '"' : '\'');
                if (!p) {
                    p = end;
                }
        }
        tfsxml_mark_set(mark, q, p, state);
        if (p == end) {
            return 0;
        }
        switch (state) {
            case tfsxml_state_resume_attr_name:
                state = tfsxml_state_resume_attr_space;
                break;
            case tfsxml_state_resume_attr_space:
                if (*p != '=') {
                    return 1; /* No value */
                }
                p++;
                state = tfsxml_state_resume_attr_equal;
                break;
            case tfsxml_state_resume_attr_equal:
                state = tfsxml_state_resume_attr_word;
                if (*p == '"' || *p == '\'') {
                    state = *p == '"' ? tfsxml_state_resume_attr_quote : tfsxml_state_resume_attr_apos;
                    p++;
                }
                break;
            default:
                return 1;
        }
    }
}

/* Attribute not complete at the previous call or in the current buffer */
static TFSXML_NOINLINE int tfsxml_attr_resume(tfsxml_string* priv, tfsxml_string* n, tfsxml_string* v) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    unsigned flags;
    int result;
    tfsxml_mark mark;

    tfsxml_mark_get(priv, &mark, tfsxml_state_resume_attr_name, tfsxml_state_resume_attr_apos, priv->flags & (TFSXML_HEADER | TFSXML_OPEN));
    if (priv->flags & TFSXML_STATE_MAX) {
        return tfsxml_leave_header(priv) ? 1 : -1; /* The skip of the attributes is already started */
    }
    flags = priv->flags;
    if (!mark.block) {
        /* What is before the attribute is consumed */
        while (p < end && *p != '>' && (*p == '/' || tfsxml_is_space(*p) || !(flags & TFSXML_OPEN))) {
            if (*p == '/') {
                flags &= ~TFSXML_OPEN;
            }
            p++;
        }
        tfsxml_move(priv, p);
        priv->flags = flags;
        if (p == end) {
            return 1;
        }
        mark.begin = p;
        mark.state = tfsxml_state_resume_attr_name;
    }
    if (*p != '>' && !tfsxml_attr_is_complete(p + mark.block * TFSXML_BLOCK, end, &mark, mark.state)) {
        tfsxml_mark_save(priv, &mark);
        return 1;
    }
    v->flags = 0;
    result = tfsxml_header_next(&p, end, &flags, n, v, 1);
    if (result <= 0) {
        tfsxml_move(priv, p);
        priv->flags = result ? (flags & ~TFSXML_HEADER) : flags;
    }
    return result;
}

/* Consume what is before the attribute, and save the position to resume from */
static TFSXML_NOINLINE int tfsxml_attr_incomplete(tfsxml_string* priv) {
    tfsxml_string n, v;
    return tfsxml_attr_resume(priv, &n, &v);
}

int tfsxml_attr(tfsxml_string* priv, tfsxml_string* n, tfsxml_string* v) {
    const char* p = priv->buf;
    unsigned flags = priv->flags;
    int result;

    if ((flags & (TFSXML_HEADER | TFSXML_STATE_MAX)) != TFSXML_HEADER) {
        return (flags & TFSXML_HEADER) ? tfsxml_attr_resume(priv, n, v) : -1;
    }

    v->flags = 0;
    result = tfsxml_header_next(&p, p + priv->len, &flags, n, v, 1);
    if (result <= 0) {
        tfsxml_move(priv, p);
        priv->flags = result ? (flags & ~TFSXML_HEADER) : flags;
    }
    else {
        return tfsxml_attr_incomplete(priv);
    }
    return result;
}

int tfsxml_value(tfsxml_string* priv, tfsxml_string* v) {
    const char* p = priv->buf;
    unsigned flags = 0;
    int result = -1;

    if (priv->flags & TFSXML_STATE_MAX) {
        tfsxml_mark mark;
        tfsxml_mark_get(priv, &mark, tfsxml_state_resume_text, tfsxml_state_resume_cdata, TFSXML_OPEN);
        if (mark.block) {
            result = tfsxml_text_end_resume(priv, &mark, &p, &flags);
        }
    }
    if (result < 0) {
        /* Exiting previous element header if needed */
        if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
            return 1;
        }

        /* Previous element must not be finished */
        if (!(priv->flags & TFSXML_OPEN)) {
            return -1;
        }
        result = tfsxml_text_end(priv, &p, &flags);
    }
    if (result) {
        return 1;
    }
    v->buf = priv->buf;
    v->len = (unsigned)(p - priv->buf);
    v->flags = flags;

    /* The rest of the element content is skipped by the next call, so the value is available without waiting for the end of the element */
    tfsxml_move(priv, p);
    priv->flags &= ~TFSXML_OPEN;
    tfsxml_set_state(priv, tfsxml_state_none, 1);
    return 0;
}

int tfsxml_enter(tfsxml_string* priv) {
    if (priv->flags & TFSXML_STATE_MAX) {
        tfsxml_mark_clear(priv);
    }

    /* Exiting previous element header if needed */
    if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
        return 1;
    }

    /* Previous element must not be finished */
    if (!(priv->flags & TFSXML_OPEN)) {
        return -1;
    }

    priv->flags &= ~TFSXML_OPEN;
    if ((priv->flags & TFSXML_DEPTH_MAX) != TFSXML_DEPTH_MAX) {
        priv->flags += TFSXML_DEPTH_ONE;
    }
    return 0;
}

int tfsxml_leave(tfsxml_string* priv) {
    unsigned level;

    tfsxml_mark_clear(priv);
    level = priv->flags >> TFSXML_LEVEL;

    if (!(priv->flags & TFSXML_LEAVING)) {
        /* An element must be entered */
        if (!(priv->flags & TFSXML_DEPTH_MAX)) {
            return -1;
        }

        /* Exiting previous element header if needed */
        if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
            return 1;
        }

        /* Current element, and previous element content if needed (not yet skipped or partially skipped) */
        level++;
        if (priv->flags & TFSXML_OPEN) {
            priv->flags &= ~TFSXML_OPEN;
            level++;
        }
        tfsxml_depth_decrease(priv);
        priv->flags |= TFSXML_LEAVING;
    }

    return tfsxml_skip(priv, level);
}

/** -------------------------------------------------------------------------
        Handling the encoded XML block
------------------------------------------------------------------------- **/

/* Decode an entity or character reference ("&" and ";" excluded), return the count of bytes or 0 if invalid */
static unsigned tfsxml_decode_reference(const char* p, const char* end, char* utf8) {
    static const char* const names[5] = { "amp", "apos", "gt", "lt", "quot" };
    static const char chars[5] = { '&', '\'', '>', '<', '"' };
    unsigned long value = 0;
    int i;

    if (p == end) {
        return 0;
    }

    if (*p != '#') {
        /* Predefined entities */
        for (i = 0; i < 5; i++) {
            const char* q = p;
            const char* name = names[i];
            if (*q != *name) {
                continue;
            }
            while (q < end && *name && *q == *name) {
                q++;
                name++;
            }
            if (q == end && !*name) {
                utf8[0] = chars[i];
                return 1;
            }
        }
        return 0;
    }

    /* Character reference */
    p++;
    if (p < end && (*p == 'x' || *p == 'X')) {
        p++;
        if (p == end) {
            return 0;
        }
        for (; p < end; p++) {
            const char c = *p;
            value <<= 4;
            if (c >= '0' && c <= '9')
                value |= (unsigned long)(c - '0');
            else if (c >= 'A' && c <= 'F')
                value |= (unsigned long)(c - ('A' - 10));
            else if (c >= 'a' && c <= 'f')
                value |= (unsigned long)(c - ('a' - 10));
            else
                return 0;
            if (value > 0x10FFFF) {
                return 0;
            }
        }
    }
    else {
        if (p == end) {
            return 0;
        }
        for (; p < end; p++) {
            const char c = *p;
            if (c < '0' || c > '9') {
                return 0;
            }
            value = value * 10 + (unsigned long)(c - '0');
            if (value > 0x10FFFF) {
                return 0;
            }
        }
    }
    if (!value || (value >= 0xD800 && value <= 0xDFFF)) {
        return 0; /* Not a valid character */
    }

    /* UTF-8 */
    if (value < 0x80) {
        utf8[0] = (char)value;
        return 1;
    }
    if (value < 0x800) {
        utf8[0] = (char)(0xC0 | (value >> 6));
        utf8[1] = (char)(0x80 | (value & 0x3F));
        return 2;
    }
    if (value < 0x10000) {
        utf8[0] = (char)(0xE0 | (value >> 12));
        utf8[1] = (char)(0x80 | ((value >> 6) & 0x3F));
        utf8[2] = (char)(0x80 | (value & 0x3F));
        return 3;
    }
    utf8[0] = (char)(0xF0 | (value >> 18));
    utf8[1] = (char)(0x80 | ((value >> 12) & 0x3F));
    utf8[2] = (char)(0x80 | ((value >> 6) & 0x3F));
    utf8[3] = (char)(0x80 | (value & 0x3F));
    return 4;
}

void tfsxml_decode(void* s, const tfsxml_string* v, void (*func)(void*, const char*, unsigned)) {
    const char* p = v->buf;
    const char* end;
    const char* begin;
    int has_cdata_end = !(v->flags & TFSXML_NO_CDATA);

    if (!(v->flags & TFSXML_DECODE)) {
        func(s, v->buf, v->len);
        return;
    }

    end = p + v->len;
    begin = p;
    while (p < end) {
        const char* q;
        while (*p != '&' && *p != '<') {
            if (++p == end) {
                func(s, begin, (unsigned)(end - begin));
                return;
            }
        }
        if (*p == '&') {
            char utf8[4];
            unsigned len;
            q = p + 1;
            while (q < end && *q != ';' && *q != '&' && *q != '<') {
                q++;
            }
            if (q < end && *q == ';' && (len = tfsxml_decode_reference(p + 1, q, utf8))) {
                if (p > begin) {
                    func(s, begin, (unsigned)(p - begin));
                }
                func(s, utf8, len);
                p = q + 1;
                begin = p;
                continue;
            }
        }
        else if (*p == '<' && has_cdata_end && tfsxml_markup_type(p, end) == tfsxml_cdata) {
            q = tfsxml_find_end(p + 9, end, ']', 2);
            if (q) {
                q++;
                if (p > begin) {
                    func(s, begin, (unsigned)(p - begin));
                }
                if (q - 3 > p + 9) {
                    func(s, p + 9, (unsigned)(q - 3 - (p + 9)));
                }
                p = q;
                begin = p;
                continue;
            }
            has_cdata_end = 0; /* Not searched again for next sections, there is none after them too */
        }
        p++;
    }
    func(s, begin, (unsigned)(end - begin));
}

/** -------------------------------------------------------------------------
        Helper functions related to tfsxml_string
------------------------------------------------------------------------- **/

int tfsxml_strcmp_charp(tfsxml_string a, const char* b) {
    const unsigned char* p = (const unsigned char*)a.buf;
    const unsigned char* q = (const unsigned char*)b;
    unsigned len = a.len;

    for (;; p++, q++, len--) {
        if (!len) {
            return *q ? -1 : 0; /* a is shorter than b or equal */
        }
        if (!*q) {
            return 1; /* a is longer than b */
        }
        if (*p != *q) {
            return (int)*p - (int)*q;
        }
    }
}

int tfsxml_strncmp_charp(tfsxml_string a, const char* b, unsigned n) {
    const unsigned char* p = (const unsigned char*)a.buf;
    const unsigned char* q = (const unsigned char*)b;
    unsigned len = a.len;

    for (; n; p++, q++, len--, n--) {
        if (!len) {
            return *q ? -1 : 0; /* a is shorter than b or equal */
        }
        if (!*q) {
            return 1; /* a is longer than b */
        }
        if (*p != *q) {
            return (int)*p - (int)*q;
        }
    }
    return 0;
}

tfsxml_string tfsxml_strstr_charp(tfsxml_string a, const char* b) {
    unsigned b_len = 0;
    while (b[b_len]) {
        b_len++;
    }
    if (!b_len) {
        return a;
    }

    /* Iterate string to be scanned */
    for (; a.len >= b_len; a.buf++, a.len--) {
        unsigned i = 0;
        while (i < b_len && a.buf[i] == b[i]) {
            i++;
        }
        if (i == b_len) {
            return a;
        }
    }
    a.buf = NULL;
    a.len = 0;
    return a;
}

/** -------------------------------------------------------------------------
        Helper functions related to namespaces in names
------------------------------------------------------------------------- **/

/* Length of the part before the last ":" + 1, 0 if there is no ":" */
static unsigned tfsxml_prefix_end(tfsxml_string a) {
    unsigned i = a.len;
    while (i && a.buf[i - 1] != ':') {
        i--;
    }
    return i;
}

tfsxml_string tfsxml_local_name(tfsxml_string a) {
    unsigned i = tfsxml_prefix_end(a);
    if (i) {
        a.buf += i;
        a.len -= i;
    }
    return a;
}

tfsxml_string tfsxml_prefix(tfsxml_string a) {
    unsigned i = tfsxml_prefix_end(a);
    if (!i) {
        a.buf = NULL;
        a.len = 0;
        return a;
    }
    a.len = i - 1;
    return a;
}

int tfsxml_strcmp_local_charp(tfsxml_string a, const char* b) {
    return tfsxml_strcmp_charp(tfsxml_local_name(a), b);
}

int tfsxml_strcmp_prefix_charp(tfsxml_string a, const char* b) {
    return tfsxml_strcmp_charp(tfsxml_prefix(a), b);
}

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
#include <float.h>
#ifndef TFSXML_NO_LIBC
    #include <stdlib.h>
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
 * bits 3-7: not used
 * bits 8-12: what is in progress (enum tfsxml_state)
 * bits 13+: count of levels of a skip of content to do or to resume,
 *           or position to resume from (count of blocks of TFSXML_BLOCK bytes after priv->buf) if the state is a "resume" one
 *
 * priv depth:
 * bit 0: no more data after the buffer (tfsxml_finish)
 * bits 1-10: count of entered elements
 */
#define TFSXML_HEADER    1u
#define TFSXML_OPEN      2u
#define TFSXML_LEAVING   4u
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

#define TFSXML_FINISHED  1u
#define TFSXML_DEPTH_ONE 2u
#define TFSXML_DEPTH_MAX (1023u * TFSXML_DEPTH_ONE)

/*
 * attribute / value flags:
 * bit 0: must be decoded
 * bit 1: it is an attribute value, it has no CDATA section
 */
#define TFSXML_DECODE TFSXML_ENCODED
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

/* Words of 8 bytes: several characters are searched in 8 bytes at once, without branch on each byte
 * Used only if it is fast: 64-bit little endian processors, and a compiler known for replacing memcpy() by a single load */
#if !defined(TFSXML_NO_WORD) && !defined(TFSXML_NO_LIBC) && ((defined(__GNUC__) && defined(__LP64__) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__) \
    || (defined(__GNUC__) && defined(_WIN64)) || (defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))))
    #define TFSXML_WORD
    #if defined(__GNUC__)
        #define tfsxml_first_bit(mask) ((unsigned)__builtin_ctzll(mask))
    #else
        #include <intrin.h>
        static __forceinline unsigned tfsxml_first_bit(uint64_t mask) {
            unsigned long i;
            _BitScanForward64(&i, mask);
            return (unsigned)i;
        }
    #endif
    /* The highest bit of a byte is set if the byte is c (or is less than c, c <= 0x80). Bytes after the first one found may be wrong */
    #define TFSXML_ALL(c)      (~(uint64_t)0 / 0xFF * (unsigned char)(c))
    #define TFSXML_ZERO(x)     (((x) - TFSXML_ALL(1)) & ~(x) & TFSXML_ALL(0x80))
    #define TFSXML_EQUAL(x, c) TFSXML_ZERO((x) ^ TFSXML_ALL(c))
    #define TFSXML_LESS(x, c)  (((x) - TFSXML_ALL(c)) & ~(x) & TFSXML_ALL(0x80))
#endif

/* Blocks: 16 bytes with SSE2 or NEON, available with all the x86-64 or ARM64 processors, else words of 8 bytes
 * A mask is not 0 if a byte is found, TFSXML_FIRST() is the position of the first one */
#if defined(TFSXML_WORD) && !defined(TFSXML_NO_SSE2) && (defined(__SSE2__) || (defined(_M_X64) && !defined(_M_ARM64EC)))
    #define TFSXML_SSE2
    #include <emmintrin.h>
    typedef __m128i tfsxml_block;
    typedef unsigned tfsxml_mask;
    #define TFSXML_LOAD(x, p)        ((x) = _mm_loadu_si128((const __m128i*)(const void*)(p)))
    #define TFSXML_FIND(x, c)        ((unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(x, _mm_set1_epi8(c))))
    #define TFSXML_FIND_OTHER(x, c)  (TFSXML_FIND(x, c) ^ 0xFFFF)
    #define TFSXML_FIND_CONTROL(x)   ((unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_min_epu8(x, _mm_set1_epi8(' ')), x))) /* Or a space */
    #define TFSXML_FIRST(mask)       tfsxml_first_bit(mask)
#elif defined(TFSXML_WORD) && !defined(TFSXML_NO_NEON) && ((defined(__aarch64__) && defined(__ARM_NEON)) || (defined(_MSC_VER) && defined(_M_ARM64)))
    #define TFSXML_NEON
    #include <arm_neon.h>
    typedef uint8x16_t tfsxml_block;
    typedef uint64_t tfsxml_mask; /* 4 bits per byte */
    #define TFSXML_MASK(x)           vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(x), 4)), 0)
    #define TFSXML_LOAD(x, p)        ((x) = vld1q_u8((const unsigned char*)(p)))
    #define TFSXML_FIND(x, c)        TFSXML_MASK(vceqq_u8(x, vdupq_n_u8((unsigned char)(c))))
    #define TFSXML_FIND_OTHER(x, c)  (~TFSXML_FIND(x, c))
    #define TFSXML_FIND_CONTROL(x)   TFSXML_MASK(vcleq_u8(x, vdupq_n_u8(' '))) /* Or a space */
    #define TFSXML_FIRST(mask)       (tfsxml_first_bit(mask) >> 2)
#elif defined(TFSXML_WORD)
    typedef uint64_t tfsxml_block;
    typedef uint64_t tfsxml_mask;
    #define TFSXML_LOAD(x, p)        memcpy(&(x), p, 8)
    #define TFSXML_FIND(x, c)        TFSXML_EQUAL(x, c)
    #define TFSXML_FIND_OTHER(x, c)  ((x) ^ TFSXML_ALL(c))
    #define TFSXML_FIND_CONTROL(x)   TFSXML_LESS(x, ' ' + 1)
    #define TFSXML_FIRST(mask)       (tfsxml_first_bit(mask) >> 3)
#endif
#if defined(TFSXML_SSE2) || defined(TFSXML_NEON)
    #define TFSXML_BLOCK_16
#endif
#ifdef TFSXML_WORD
    #define TFSXML_BLOCK_SIZE        ((int)sizeof(tfsxml_block))
#endif

/* AVX2 (32 bytes) for long contents only, short ones are faster with SSE2
 * Used if the processor has it, this is checked at runtime. Else the content is handled only by the SSE2 code, with same results */
#if defined(TFSXML_SSE2) && !defined(TFSXML_NO_AVX2)
    #if defined(__AVX2__)
        #define TFSXML_AVX2
        #define tfsxml_has_avx2() 1
    #elif defined(__GNUC__) && ((defined(__clang__) && __clang_major__ >= 4) || (!defined(__clang__) && __GNUC__ >= 8))
        #define TFSXML_AVX2 __attribute__((target("avx2")))
        #include <cpuid.h>
        #define tfsxml_cpuid(info, leaf) __cpuid_count(leaf, 0, info[0], info[1], info[2], info[3])
        #define tfsxml_get(known)        __atomic_load_n(&known, __ATOMIC_RELAXED)
        #define tfsxml_set(known, value) __atomic_store_n(&known, value, __ATOMIC_RELAXED)
        static unsigned tfsxml_xgetbv(void) {
            unsigned low, high;
            __asm__ __volatile__("xgetbv" : "=a"(low), "=d"(high) : "c"(0));
            (void)high;
            return low;
        }
    #elif defined(_MSC_VER) && !defined(__clang__)
        #define TFSXML_AVX2
        #define tfsxml_cpuid(info, leaf) __cpuidex((int*)info, leaf, 0)
        #define tfsxml_get(known)        (*(volatile int*)&known)
        #define tfsxml_set(known, value) (*(volatile int*)&known = value)
        #define tfsxml_xgetbv()          ((unsigned)_xgetbv(0))
    #endif
#endif
#if defined(TFSXML_AVX2) && !defined(tfsxml_has_avx2)
/* The compilers provide a function for that, but it is bigger than the whole AVX2 code */
static int tfsxml_has_avx2(void) {
    static int known = 0; /* 1: no, 2: yes. Several threads may set it, to the same value */
    int result = tfsxml_get(known);
    if (!result) {
        unsigned info[4];
        result = 1;
        tfsxml_cpuid(info, 0);
        if (info[0] >= 7) {
            tfsxml_cpuid(info, 1);
            if ((info[2] & 0x18000000) == 0x18000000 && (tfsxml_xgetbv() & 6) == 6) { /* AVX, and its registers are saved by the system */
                tfsxml_cpuid(info, 7);
                if (info[1] & 0x20) {
                    result = 2;
                }
            }
        }
        tfsxml_set(known, result);
    }
    return result == 2;
}
#endif
#ifdef TFSXML_AVX2
#include <immintrin.h>
#define TFSXML_LOAD_32(p)    _mm256_loadu_si256((const __m256i*)(const void*)(p))
#define TFSXML_FIND_32(x, c) ((unsigned)_mm256_movemask_epi8(_mm256_cmpeq_epi8(x, c)))

/* First a or b in [p, end), or a position without them before it and less than 32 bytes before the end */
TFSXML_AVX2 static const char* tfsxml_find_avx2(const char* p, const char* end, char a, char b) {
    const __m256i all_a = _mm256_set1_epi8(a), all_b = _mm256_set1_epi8(b);
    for (; end - p >= 32; p += 32) {
        const __m256i x = TFSXML_LOAD_32(p);
        const unsigned found = TFSXML_FIND_32(x, all_a) | TFSXML_FIND_32(x, all_b);
        if (found) {
            return p + tfsxml_first_bit(found);
        }
    }
    return p;
}

/* Same, and copy in out what is before the returned position. At least end - p bytes are available in out */
TFSXML_AVX2 static const char* tfsxml_copy_avx2(char* out, const char* p, const char* end, char a, char b) {
    const __m256i all_a = _mm256_set1_epi8(a), all_b = _mm256_set1_epi8(b);
    for (; end - p >= 32; p += 32, out += 32) {
        const __m256i x = TFSXML_LOAD_32(p);
        const unsigned found = TFSXML_FIND_32(x, all_a) | TFSXML_FIND_32(x, all_b);
        _mm256_storeu_si256((__m256i*)(void*)out, x);
        if (found) {
            return p + tfsxml_first_bit(found);
        }
    }
    return p;
}
#endif

/* Functions handling all the cases, called if the short code for the most usual ones is not enough. They must not slow down this short code */
#if !defined(TFSXML_WORD)
    #define TFSXML_GENERIC /* No short code */
#elif defined(__GNUC__)
    #define TFSXML_GENERIC __attribute__((noinline))
#else
    #define TFSXML_GENERIC __declspec(noinline)
#endif

/* First c in [p, end), NULL if not found
 * Searched characters are often near, the first bytes are tested before calling memchr() (faster for long content only) */
#ifndef TFSXML_NEAR
    #define TFSXML_NEAR 16
#endif
static const char* tfsxml_find(const char* p, const char* end, char c) {
#ifndef TFSXML_NO_LIBC
#ifdef TFSXML_WORD
    int i;
    if (p < end && *p == c) {
        return p;
    }
    for (i = 0; i < 4 && end - p >= TFSXML_BLOCK_SIZE; i++, p += TFSXML_BLOCK_SIZE) {
        tfsxml_block x;
        tfsxml_mask found;
        TFSXML_LOAD(x, p);
        found = TFSXML_FIND(x, c);
        if (found) {
            return p + TFSXML_FIRST(found);
        }
    }
    {
#endif
    const char* near_end = end - p > TFSXML_NEAR ? p + TFSXML_NEAR : end;
    for (; p < near_end; p++) {
        if (*p == c) {
            return p;
        }
    }
#ifdef TFSXML_WORD
    }
#endif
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

#ifdef TFSXML_AVX2
/* Same as tfsxml_find_content, from the position p in a long content */
TFSXML_AVX2 static const char* tfsxml_find_content_avx2(const char* p, const char* end, char c, unsigned* has_reference, unsigned flag) {
    p = tfsxml_find_avx2(p, end, c, '&');
    while (p < end && *p != c && *p != '&') {
        p++;
    }
    if (p < end && *p == '&') {
        *has_reference = flag;
        while (p < end && *p != c) {
            p++;
            p = tfsxml_find_avx2(p, end, c, c);
        }
    }
    return p < end ? p : NULL;
}
#endif

/* Same, has_reference is set to flag if there is a "&" before c */
static const char* tfsxml_find_content(const char* p, const char* end, char c, unsigned* has_reference, unsigned flag) {
    const char* q;
#ifdef TFSXML_WORD
#ifdef TFSXML_AVX2
    const char* begin = p;
#endif
    while (end - p >= TFSXML_BLOCK_SIZE) {
        tfsxml_block x;
        tfsxml_mask found, reference;
        TFSXML_LOAD(x, p);
        found = TFSXML_FIND(x, c);
        reference = TFSXML_FIND(x, '&');
        if (found | reference) {
            if (!found) {
                *has_reference = flag;
                /* The other ones are not useful */
                return tfsxml_find(p + TFSXML_BLOCK_SIZE, end, c);
            }
            if (reference & (found ^ (found - 1))) {
                *has_reference = flag;
            }
            return p + TFSXML_FIRST(found);
        }
        p += TFSXML_BLOCK_SIZE;
#ifdef TFSXML_AVX2
        if (p - begin >= 64 && tfsxml_has_avx2()) {
            return tfsxml_find_content_avx2(p, end, c, has_reference, flag); /* Nothing after it, so short contents do not have the cost of a call */
        }
#endif
    }
#endif
    q = tfsxml_find(p, end, c);
    if (q && *has_reference != flag && tfsxml_find(p, q, '&')) {
        *has_reference = flag;
    }
    return q;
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
#ifdef TFSXML_WORD
    while (end - p >= TFSXML_BLOCK_SIZE) {
        tfsxml_block x;
        tfsxml_mask found;
        TFSXML_LOAD(x, p);
        found = TFSXML_FIND_CONTROL(x) | TFSXML_FIND(x, '/') | TFSXML_FIND(x, '>');
        if (found) {
            p += TFSXML_FIRST(found);
            if (tfsxml_is_name_end(*p)) {
                return p;
            }
            p++; /* Other control character */
            continue;
        }
        p += TFSXML_BLOCK_SIZE;
    }
#endif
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

/* Same, for "<!" */
static int tfsxml_markup_type_other(const char* p, const char* end) {
    static const char cdata[] = "<![CDATA[";
    int i;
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

static TFSXML_INLINE int tfsxml_markup_type(const char* p, const char* end) {
    if (end - p < 2) {
        return tfsxml_incomplete;
    }
    if (p[1] == '/') {
        return tfsxml_end_tag;
    }
    if (p[1] == '!') {
        return tfsxml_markup_type_other(p, end);
    }
    return p[1] == '?' ? tfsxml_pi : tfsxml_element;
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

static void tfsxml_move(tfsxml_parser* priv, const char* p) {
    priv->len -= (unsigned)(p - priv->buf);
    priv->buf = p;
}

static void tfsxml_set_state(tfsxml_parser* priv, int state, unsigned level) {
    if (level > TFSXML_LEVEL_MAX) {
        level = TFSXML_LEVEL_MAX; /* Too many levels */
    }
    priv->flags = (priv->flags & ((1u << TFSXML_STATE) - 1)) | ((unsigned)state << TFSXML_STATE) | (level << TFSXML_LEVEL);
}

/* Get and remove the position to resume from, only if the state is in [state_min, state_max] and flags are the expected ones
 * (else the caller did not call the same function again, the search is done again from the start of the item) */
static TFSXML_NOINLINE void tfsxml_mark_get(tfsxml_parser* priv, tfsxml_mark* mark, int state_min, int state_max, unsigned flags) {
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

static TFSXML_NOINLINE void tfsxml_mark_clear(tfsxml_parser* priv) {
    if ((priv->flags & TFSXML_STATE_MAX) >> TFSXML_STATE >= (unsigned)tfsxml_state_resume_text) {
        tfsxml_set_state(priv, tfsxml_state_none, 0);
    }
}

static void tfsxml_mark_save(tfsxml_parser* priv, const tfsxml_mark* mark) {
    if (mark->block) {
        tfsxml_set_state(priv, mark->state, mark->block);
    }
}

/* One entered element less, no change if there is no entered element (junk end tag) */
static void tfsxml_depth_decrease(tfsxml_parser* priv) {
    if (priv->depth >= TFSXML_DEPTH_ONE) {
        priv->depth -= TFSXML_DEPTH_ONE;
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
            unsigned value_flags = 0;
            const char* q = decode ? tfsxml_find_content(p + 1, end, *p, &value_flags, TFSXML_DECODE | TFSXML_NO_CDATA) : tfsxml_find(p + 1, end, *p);
            v->buf = p + 1;
            if (!q) {
                return 1;
            }
            v->len = (unsigned)(q - v->buf);
            v->flags = value_flags;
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
            if (decode && tfsxml_find(v->buf, p, '&')) {
                v->flags = TFSXML_DECODE | TFSXML_NO_CDATA;
            }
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

static TFSXML_NOINLINE int tfsxml_leave_header_resume(tfsxml_parser* priv) {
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
static int tfsxml_leave_header(tfsxml_parser* priv) {
    const char* p = priv->buf;
    unsigned flags = priv->flags;
    tfsxml_string n, v;
    int result;
    if (flags & TFSXML_STATE_MAX) {
        return tfsxml_leave_header_resume(priv);
    }
    if (priv->len && *p == '>') {
        /* No attribute, or all of them are read */
        tfsxml_move(priv, p + 1);
        priv->flags = flags & ~TFSXML_HEADER;
        return 0;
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

#ifdef TFSXML_BLOCK_16
/* Skip of the content by 64 bytes, without test of each character, only for the most usual markups: end tag, and start tag with attributes having
 * a value between double quotes just after the equal sign. Stops before other markups, to be handled by the caller, or at the end of the last level
 * FIND(c) is the place of c in the 64 bytes at p, bit i is for byte i */
#define TFSXML_SKIP_BLOCKS(FIND) \
    while (end - p >= 64) { \
        uint64_t lower = FIND('<'); \
        const uint64_t greater = FIND('>'), slash = FIND('/'), equal = FIND('='); \
        unsigned done = 64; \
        while (lower) { \
            const unsigned begin = tfsxml_first_bit(lower); \
            const uint64_t after = ~(uint64_t)1 << (begin & 63); \
            uint64_t last = greater & after, tag; \
            if (!last || (tag = after & (last ^ (last - 1)), begin >= 61 || p[begin + 1] == '!' || p[begin + 1] == '?')) { \
                done = begin; \
                break; \
            } \
            if (p[begin + 1] == '/') { \
                *level -= 1; \
            } \
            else if (!(equal & tag)) { \
                *level += !(slash & tag); \
            } \
            else { \
                last = tfsxml_attributes_end(FIND('"'), FIND(' '), greater, slash, equal, begin); \
                if (!last) { \
                    done = begin; \
                    break; \
                } \
                *level += !(slash & last >> 1); \
            } \
            done = tfsxml_first_bit(last) + 1; \
            if (!*level) { \
                return p + done; \
            } \
            if (done == 64) { \
                break; \
            } \
            lower &= ~(uint64_t)0 << done; \
            done = 64; \
        } \
        if (!done) { \
            break; \
        } \
        p += done; \
    } \
    return p;

/* Place of the end of a start tag having attributes, 0 if it is not in the 64 bytes or if it is not an usual tag */
static TFSXML_INLINE uint64_t tfsxml_attributes_end(uint64_t quote, uint64_t space, uint64_t greater, uint64_t slash, uint64_t equal, unsigned begin) {
    const uint64_t after = ~(uint64_t)1 << begin;
    uint64_t outside, last, tag;

    /* Bytes after an even count of quotes, quotes before the tag are not counted */
    outside = quote & after;
    outside ^= outside << 1;
    outside ^= outside << 2;
    outside ^= outside << 4;
    outside ^= outside << 8;
    outside ^= outside << 16;
    outside ^= outside << 32;
    outside = ~outside;

    greater &= outside & after;
    last = greater & (~greater + 1);
    tag = after & (last | (last - 1));
    equal &= outside & tag;
    if (!last || !equal
        || ((equal << 1 ^ (quote & ~outside)) & tag) /* A quote is only the start or the end of a value, and there is no other kind of value */
        || (slash & outside & tag & ~(last >> 1)) /* Something after the slash */
        || !(space & tag & ((equal & (~equal + 1)) - 1))) { /* No space after the name */
        return 0;
    }
    return last;
}

/* Bit i is set if byte i of the 64 ones is c */
static uint64_t tfsxml_find_in_64(const char* p, char c) {
#ifdef TFSXML_NEON
    static const unsigned char bits[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
    const uint8x16_t all = vdupq_n_u8((unsigned char)c), bit = vld1q_u8(bits);
    const uint8x16_t x0 = vandq_u8(vceqq_u8(vld1q_u8((const unsigned char*)p), all), bit);
    const uint8x16_t x1 = vandq_u8(vceqq_u8(vld1q_u8((const unsigned char*)p + 16), all), bit);
    const uint8x16_t x2 = vandq_u8(vceqq_u8(vld1q_u8((const unsigned char*)p + 32), all), bit);
    const uint8x16_t x3 = vandq_u8(vceqq_u8(vld1q_u8((const unsigned char*)p + 48), all), bit);
    const uint8x16_t sum = vpaddq_u8(vpaddq_u8(x0, x1), vpaddq_u8(x2, x3));
    return vgetq_lane_u64(vreinterpretq_u64_u8(vpaddq_u8(sum, sum)), 0);
#else
    uint64_t result = 0;
    int i;
    for (i = 48; i >= 0; i -= 16) {
        tfsxml_block x;
        TFSXML_LOAD(x, p + i);
        result = result << 16 | TFSXML_FIND(x, c);
    }
    return result;
#endif
}

static const char* tfsxml_skip_blocks(const char* p, const char* end, unsigned* level) {
    #define TFSXML_FIND_64(c) tfsxml_find_in_64(p, c)
    TFSXML_SKIP_BLOCKS(TFSXML_FIND_64)
    #undef TFSXML_FIND_64
}

#ifdef TFSXML_AVX2
TFSXML_AVX2 static const char* tfsxml_skip_avx2(const char* p, const char* end, unsigned* level) {
    #define TFSXML_FIND_64(c) ((uint64_t)TFSXML_FIND_32(TFSXML_LOAD_32(p + 32), _mm256_set1_epi8(c)) << 32 | TFSXML_FIND_32(TFSXML_LOAD_32(p), _mm256_set1_epi8(c)))
    TFSXML_SKIP_BLOCKS(TFSXML_FIND_64)
    #undef TFSXML_FIND_64
}
#endif
#endif

/* Skip content until the end of level count of elements
 * return 0 when done, 1 if more data is needed (count of levels and state are kept for resuming) */
static int tfsxml_skip(tfsxml_parser* priv, unsigned level) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    int state = (int)((priv->flags & TFSXML_STATE_MAX) >> TFSXML_STATE);
#ifdef TFSXML_BLOCK_16
    unsigned wait = 0;
#endif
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
        const char* q;
        int type;
#ifdef TFSXML_BLOCK_16
        if (!wait) {
            q = p;
#ifdef TFSXML_AVX2
            if (tfsxml_has_avx2()) {
                p = tfsxml_skip_avx2(p, end, &level);
            }
            else
#endif
            p = tfsxml_skip_blocks(p, end, &level);
            if (!level) {
                tfsxml_move(priv, p);
                tfsxml_set_state(priv, tfsxml_state_none, 0);
                priv->flags &= ~TFSXML_LEAVING;
                return 0;
            }
            wait = p == q ? 8 : 0; /* Not tried again immediately if it is not useful with this content */
        }
        else {
            wait--;
        }
#endif
        q = tfsxml_find(p, end, '<');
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
            if (q < end && *q == '>') {
                level++; /* No attribute */
                p = q + 1;
                continue;
            }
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
static TFSXML_NOINLINE int tfsxml_text_end_resume(tfsxml_parser* priv, tfsxml_mark* mark, const char** pp, unsigned* pflags) {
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
static TFSXML_INLINE int tfsxml_text_end(tfsxml_parser* priv, const char** pp, unsigned* pflags) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    unsigned flags = 0;
    tfsxml_mark mark;
    for (;;) {
        const char* q = tfsxml_find_content(p, end, '<', &flags, TFSXML_DECODE);
        int type;
        if (!q) {
            break; /* Text may continue after the end of the buffer */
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

int tfsxml_init(tfsxml_parser* priv, const void* buf, unsigned len, unsigned version) {
    static const char bom[] = "\xEF\xBB\xBF";
    const char* buf_8 = (const char*)buf;
    unsigned i;

    if (version != 0) {
        return -1;
    }

    /* BOM detection */
    for (i = 0; i < 3 && i < len && buf_8[i] == bom[i]; i++) {
    }
    if (i == 3) {
        buf_8 += 3;
        len -= 3;
    }
    else if (i == len) {
        return 1;
    }

    /* Skip leading whitespaces */
    while (len && tfsxml_is_space(*buf_8)) {
        buf_8++;
        len--;
    }

    /* Start detection */
    if (!len) {
        return 1;
    }
    if (*buf_8 != '<') {
        return -1;
    }

    /* Init */
    priv->buf = buf_8;
    priv->len = len;
    priv->flags = 0;
    priv->depth = 0;

    return 0;
}

int tfsxml_feed(tfsxml_parser* priv, const void* buf, unsigned len) {
    if (len < priv->len) {
        return -1; /* The part not yet consumed is missing */
    }
    priv->buf = (const char*)buf;
    priv->len = len;
    priv->depth &= ~TFSXML_FINISHED;
    return 0;
}

int tfsxml_finish(tfsxml_parser* priv) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    priv->depth |= TFSXML_FINISHED;
    tfsxml_mark_clear(priv);
    if (priv->depth != TFSXML_FINISHED || priv->flags) {
        return 1; /* An element is not finished */
    }
    while (p < end && tfsxml_is_space(*p)) {
        p++;
    }
    return p < end ? 1 : 0;
}

/* Skip what remains of the previous element (header, content not entered), return 1 if more data is needed */
static int tfsxml_skip_previous(tfsxml_parser* priv) {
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
static TFSXML_NOINLINE int tfsxml_next_resume(tfsxml_parser* priv, tfsxml_string* n) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    const char* q;
    int type;
    tfsxml_mark mark;

    tfsxml_mark_get(priv, &mark, tfsxml_state_resume_markup, tfsxml_state_resume_subset_pi, 0);
    if ((priv->flags & (TFSXML_STATE_MAX | TFSXML_HEADER | TFSXML_OPEN)) || p == end || *p != '<') {
        return 2; /* A skip is in progress, or another function was called before */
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

static TFSXML_GENERIC int tfsxml_next_generic(tfsxml_parser* priv, tfsxml_string* n) {
    const char* p;
    const char* end;

    if (priv->flags & TFSXML_STATE_MAX) {
        const int result = tfsxml_next_resume(priv, n);
        if (result != 2) {
            return result;
        }
    }
    if (priv->flags && tfsxml_skip_previous(priv)) {
        return 1;
    }

    p = priv->buf;
    end = p + priv->len;
    for (;;) {
        const char* q = p < end && *p == '<' ? p : tfsxml_find(p, end, '<');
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
        if (type == tfsxml_end_tag) {
            q = tfsxml_find_name_end(p + 2, end);
            if (q < end && *q == '>') {
                n->buf = p + 2;
                n->len = (unsigned)(q - n->buf);
                n->flags = 0;
                tfsxml_move(priv, q + 1);
                tfsxml_depth_decrease(priv);
                return -1;
            }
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
    if (priv->depth == TFSXML_FINISHED && !priv->len) {
        n->buf = NULL;
        n->len = 0;
        n->flags = 0;
        return -1; /* End of the content */
    }
    return 1;
}

int tfsxml_next(tfsxml_parser* priv, tfsxml_string* n) {
#ifdef TFSXML_WORD
    /* Most usual case: short name of an element or end tag, preceded by a short text or by the end tag of an element with its value read */
    const char* p = priv->buf;
    if (priv->len >= 4 * (unsigned)TFSXML_BLOCK_SIZE && !(priv->flags & ~(1u << TFSXML_LEVEL))) {
        tfsxml_block x;
        tfsxml_mask found;
        if (priv->flags) {
            if (p[0] != '<' || p[1] != '/') {
                return tfsxml_next_generic(priv, n);
            }
            TFSXML_LOAD(x, p + 2);
            found = TFSXML_FIND(x, '>');
            if (!found) {
                return tfsxml_next_generic(priv, n);
            }
            p += 3 + TFSXML_FIRST(found);
        }
        if (*p != '<') {
            TFSXML_LOAD(x, p);
            found = TFSXML_FIND(x, '<');
            if (!found) {
                return tfsxml_next_generic(priv, n);
            }
            p += TFSXML_FIRST(found);
        }
        p++;
        if (*p != '!' && *p != '?') {
            const int is_end = *p == '/';
            p += is_end;
            TFSXML_LOAD(x, p);
            found = TFSXML_FIND_CONTROL(x) | TFSXML_FIND(x, '/') | TFSXML_FIND(x, '>');
            if (found) {
                const char* q = p + TFSXML_FIRST(found);
                if (is_end ? *q == '>' : tfsxml_is_name_end(*q)) {
                    n->buf = p;
                    n->len = (unsigned)(q - p);
                    n->flags = 0;
                    tfsxml_move(priv, q + is_end);
                    if (is_end) {
                        priv->flags = 0;
                        tfsxml_depth_decrease(priv);
                        return -1;
                    }
                    priv->flags = TFSXML_HEADER | TFSXML_OPEN;
                    return 0;
                }
            }
        }
    }
#endif
    return tfsxml_next_generic(priv, n);
}

/* No more data and no entered element: the text is until the end of the content, except if there is incomplete markup in it */
static TFSXML_NOINLINE int tfsxml_text_last(tfsxml_parser* priv, tfsxml_string* v) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    const char* q;
    if (p == end) {
        return -1;
    }
    while ((q = tfsxml_find_cold(p, end, '<')) != NULL) {
        if (tfsxml_markup_type(q, end) != tfsxml_cdata || (p = tfsxml_find_end_cold(q + 9, end, ']', 2)) == NULL) {
            return 1;
        }
        p++;
    }
    tfsxml_mark_clear(priv);
    v->buf = priv->buf;
    v->len = priv->len;
    v->flags = tfsxml_find_cold(priv->buf, end, '<') || tfsxml_find_cold(priv->buf, end, '&') ? TFSXML_DECODE : 0;
    tfsxml_move(priv, end);
    return 0;
}

#ifdef TFSXML_WORD
/* Most usual case: length of a short text starting at p and followed by a tag, -1 if it is something else */
static TFSXML_INLINE int tfsxml_text_short(const char* p, const char* end, unsigned* flags) {
    if (end - p > TFSXML_BLOCK_SIZE) {
        tfsxml_block x;
        tfsxml_mask found;
        TFSXML_LOAD(x, p);
        found = TFSXML_FIND(x, '<');
        if (found) {
            const int len = (int)TFSXML_FIRST(found);
            if (p[len + 1] != '!') {
                *flags = TFSXML_FIND(x, '&') & (found ^ (found - 1)) ? TFSXML_DECODE : 0;
                return len;
            }
        }
    }
    return -1;
}
#endif

static TFSXML_GENERIC int tfsxml_text_generic(tfsxml_parser* priv, tfsxml_string* v) {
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
        if (priv->flags && tfsxml_skip_previous(priv)) {
            return 1;
        }
        result = tfsxml_text_end(priv, &p, &flags);
    }
    if (result) {
        return priv->depth == TFSXML_FINISHED ? tfsxml_text_last(priv, v) : 1;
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

int tfsxml_text(tfsxml_parser* priv, tfsxml_string* v) {
#ifdef TFSXML_WORD
    if (!priv->flags) {
        unsigned flags;
        const char* p = priv->buf;
        const int len = tfsxml_text_short(p, p + priv->len, &flags);
        if (len >= 0) {
            if (!len) {
                return -1;
            }
            v->buf = p;
            v->len = (unsigned)len;
            v->flags = flags;
            tfsxml_move(priv, p + len);
            return 0;
        }
    }
#endif
    return tfsxml_text_generic(priv, v);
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
static TFSXML_NOINLINE int tfsxml_attr_resume(tfsxml_parser* priv, tfsxml_string* n, tfsxml_string* v) {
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
static TFSXML_NOINLINE int tfsxml_attr_incomplete(tfsxml_parser* priv) {
    tfsxml_string n, v;
    return tfsxml_attr_resume(priv, &n, &v);
}

static TFSXML_GENERIC int tfsxml_attr_generic(tfsxml_parser* priv, tfsxml_string* n, tfsxml_string* v) {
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

int tfsxml_attr(tfsxml_parser* priv, tfsxml_string* n, tfsxml_string* v) {
#ifdef TFSXML_WORD
    /* Most usual cases: 1 space, short name, no space around "=", short quoted value. Or end of the header */
    const char* p = priv->buf;
    if (priv->flags == (TFSXML_HEADER | TFSXML_OPEN) && priv->len >= 4 * (unsigned)TFSXML_BLOCK_SIZE) {
        if (*p == '>') {
            v->flags = 0;
            tfsxml_move(priv, p + 1);
            priv->flags = TFSXML_OPEN;
            return -1;
        }
        if (*p == ' ') {
            const char* name = ++p;
            const char* name_max = p + TFSXML_BLOCK_SIZE;
            while (p < name_max && !tfsxml_is_attr_name_end(*p)) {
                p++;
            }
            if (p > name && p[0] == '=' && (p[1] == '"' || p[1] == '\'')) {
                const unsigned name_len = (unsigned)(p - name);
                tfsxml_block x;
                tfsxml_mask found;
                p += 2;
                TFSXML_LOAD(x, p);
                found = TFSXML_FIND(x, p[-1]);
                if (found) {
                    n->buf = name;
                    n->len = name_len;
                    n->flags = 0;
                    v->buf = p;
                    v->len = TFSXML_FIRST(found);
                    v->flags = TFSXML_FIND(x, '&') & (found ^ (found - 1)) ? TFSXML_DECODE | TFSXML_NO_CDATA : 0;
                    tfsxml_move(priv, p + v->len + 1);
                    return 0;
                }
            }
        }
    }
#endif
    return tfsxml_attr_generic(priv, n, v);
}

static TFSXML_GENERIC int tfsxml_value_generic(tfsxml_parser* priv, tfsxml_string* v) {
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

int tfsxml_value(tfsxml_parser* priv, tfsxml_string* v) {
#ifdef TFSXML_WORD
    const char* p = priv->buf;
    if (priv->flags == TFSXML_OPEN || (priv->flags == (TFSXML_HEADER | TFSXML_OPEN) && priv->len && *p == '>')) {
        unsigned flags;
        int len;
        p += priv->flags & TFSXML_HEADER;
        len = tfsxml_text_short(p, priv->buf + priv->len, &flags);
        if (len >= 0) {
            v->buf = p;
            v->len = (unsigned)len;
            v->flags = flags;
            tfsxml_move(priv, p + len);
            priv->flags = 1u << TFSXML_LEVEL; /* The rest of the element content is skipped by the next call */
            return 0;
        }
    }
#endif
    return tfsxml_value_generic(priv, v);
}

int tfsxml_enter(tfsxml_parser* priv) {
    if (priv->flags & TFSXML_STATE_MAX) {
        tfsxml_mark_clear(priv);
    }

    /* Exiting previous element header if needed */
    if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
        return 1;
    }

    /* Previous element must not be finished, and the count of levels is limited */
    if (!(priv->flags & TFSXML_OPEN) || priv->depth >= TFSXML_DEPTH_MAX) {
        return -1;
    }

    priv->flags &= ~TFSXML_OPEN;
    priv->depth += TFSXML_DEPTH_ONE;
    return 0;
}

int tfsxml_leave(tfsxml_parser* priv) {
    unsigned level;

    tfsxml_mark_clear(priv);
    level = priv->flags >> TFSXML_LEVEL;

    if (!(priv->flags & TFSXML_LEAVING)) {
        /* An element must be entered */
        if (priv->depth < TFSXML_DEPTH_ONE) {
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
#ifdef TFSXML_WORD
        while (end - p >= TFSXML_BLOCK_SIZE) {
            tfsxml_block x;
            tfsxml_mask found;
            TFSXML_LOAD(x, p);
            found = TFSXML_FIND(x, '&') | TFSXML_FIND(x, '<');
            if (found) {
                p += TFSXML_FIRST(found);
                break;
            }
            p += TFSXML_BLOCK_SIZE;
        }
        if (p == end) {
            break;
        }
#endif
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

static void tfsxml_copy(char* out, const char* in, unsigned len) {
#ifdef TFSXML_WORD
    /* Most of contents are short, memcpy() with a constant size is not a call */
    if (len >= 8 && len <= 64) {
        const char* last = in + len - 8;
        char* out_last = out + len - 8;
        do {
            memcpy(out, in, 8);
            out += 8;
            in += 8;
        } while (in < last);
        memcpy(out_last, last, 8);
        return;
    }
    if (len > 64) {
        memcpy(out, in, len);
        return;
    }
    if (len >= 4) {
        memcpy(out, in, 4);
        memcpy(out + len - 4, in + len - 4, 4);
        return;
    }
#endif
    for (; len; len--) {
        *out++ = *in++;
    }
}

struct tfsxml_buffer {
    char*    buf;
    unsigned size;
    unsigned len;
};

static void tfsxml_buffer_append(void* s, const char* buf, unsigned len) {
    struct tfsxml_buffer* b = (struct tfsxml_buffer*)s;
    if (b->len < b->size) {
        tfsxml_copy(b->buf + b->len, buf, len < b->size - b->len ? len : b->size - b->len);
    }
    b->len += len;
}

#ifdef TFSXML_WORD
/* Decode in a buffer having at least v->len + 1 bytes (the decoded content is never longer), copy and search are done at the same time */
static unsigned tfsxml_decode_direct(char* out, const tfsxml_string* v) {
    char* out_begin = out;
    const char* p = v->buf;
    const char* end = p + v->len;
    int has_cdata_end = !(v->flags & TFSXML_NO_CDATA);
#ifdef TFSXML_AVX2
    const int is_long = v->len >= 128 && tfsxml_has_avx2();
#endif
    while (p < end) {
        const char* q;
#ifdef TFSXML_AVX2
        if (is_long) {
            q = tfsxml_copy_avx2(out, p, end, '&', '<');
            out += q - p;
            p = q;
        }
#endif
        while (end - p >= TFSXML_BLOCK_SIZE) {
            tfsxml_block x;
            tfsxml_mask found;
            TFSXML_LOAD(x, p);
            memcpy(out, &x, sizeof(x));
            found = TFSXML_FIND(x, '&') | TFSXML_FIND(x, '<');
            if (found) {
                p += TFSXML_FIRST(found);
                out += TFSXML_FIRST(found);
                break;
            }
            p += TFSXML_BLOCK_SIZE;
            out += TFSXML_BLOCK_SIZE;
        }
        while (p < end && *p != '&' && *p != '<') {
            *out++ = *p++;
        }
        if (p == end) {
            break;
        }
        if (*p == '&') {
            q = p + 1;
            while (q < end && *q != ';' && *q != '&' && *q != '<') {
                q++;
            }
            if (q < end && *q == ';') {
                const unsigned len = tfsxml_decode_reference(p + 1, q, out);
                if (len) {
                    out += len;
                    p = q + 1;
                    continue;
                }
            }
        }
        else if (has_cdata_end && tfsxml_markup_type(p, end) == tfsxml_cdata) {
            q = tfsxml_find_end(p + 9, end, ']', 2);
            if (q) {
                if (q - 2 > p + 9) {
                    const unsigned len = (unsigned)(q - 2 - (p + 9));
                    tfsxml_copy(out, p + 9, len);
                    out += len;
                }
                p = q + 1;
                continue;
            }
            has_cdata_end = 0; /* Not searched again for next sections, there is none after them too */
        }
        *out++ = *p++;
    }
    *out = '\0';
    return (unsigned)(out - out_begin);
}
#endif

unsigned tfsxml_decode_buffer(char* buf, unsigned size, const tfsxml_string* v) {
    struct tfsxml_buffer b;
    b.buf = buf;
    b.size = size;
    b.len = 0;
#ifdef TFSXML_WORD
    if ((v->flags & TFSXML_DECODE) && size > v->len) {
        return tfsxml_decode_direct(buf, v);
    }
#endif
    if (!(v->flags & TFSXML_DECODE)) {
        tfsxml_buffer_append(&b, v->buf, v->len);
    }
    else if (v->len) {
        tfsxml_decode(&b, v, tfsxml_buffer_append);
    }
    if (size) {
        buf[b.len < size ? b.len : size - 1] = '\0';
    }
    return b.len;
}

/* Comparison of decoded content */
struct tfsxml_compare {
    const char* expected; /* What remains to compare, NULL if different */
};

static void tfsxml_compare_append(void* s, const char* buf, unsigned len) {
    struct tfsxml_compare* c = (struct tfsxml_compare*)s;
    const char* expected = c->expected;
    if (!expected) {
        return;
    }
    for (; len; buf++, expected++, len--) {
        if (!*expected || *buf != *expected) {
            c->expected = NULL;
            return;
        }
    }
    c->expected = expected;
}

int tfsxml_equal(tfsxml_string a, const char* b) {
    unsigned i;
    if (!a.buf) {
        return 0;
    }
    if (a.flags & TFSXML_DECODE) {
        struct tfsxml_compare c;
        c.expected = b;
        tfsxml_decode(&c, &a, tfsxml_compare_append);
        return c.expected && !*c.expected;
    }
    for (i = 0; i < a.len; i++) {
        if (!b[i] || a.buf[i] != b[i]) {
            return 0;
        }
    }
    return !b[i];
}

tfsxml_type_t tfsxml_type(const tfsxml_string* n) {
    const char* p = n->buf;
    if (!p) {
        return TFSXML_NONE;
    }
    if (!n->len || (*p != '?' && *p != '!')) {
        return TFSXML_ELEMENT;
    }
    if (*p == '?') {
        return TFSXML_INSTRUCTION;
    }
    return n->len >= 3 && p[1] == '-' && p[2] == '-' ? TFSXML_COMMENT : TFSXML_DECLARATION;
}

/** -------------------------------------------------------------------------
        Conversion to numbers and booleans
------------------------------------------------------------------------- **/

/* Text without surrounding whitespaces, decoded in small if needed. Return NULL if it is not available */
static const char* tfsxml_number_text(const tfsxml_string* v, char* small, unsigned size, const char** end) {
    const char* p = v->buf;
    unsigned len = v->len;
    if (!p) {
        return NULL;
    }
    if (v->flags & TFSXML_DECODE) {
        len = tfsxml_decode_buffer(small, size, v);
        if (len >= size) {
            return NULL; /* Too long for being a number having escaped characters */
        }
        p = small;
    }
    while (len && tfsxml_is_space(*p)) {
        p++;
        len--;
    }
    while (len && tfsxml_is_space(p[len - 1])) {
        len--;
    }
    *end = p + len;
    return p;
}

/* Absolute value of an integer and its sign */
static int tfsxml_get_integer(const tfsxml_string* v, uint64_t* value, int* negative) {
    char small[64];
    const char* end;
    const char* p = tfsxml_number_text(v, small, sizeof(small), &end);
    uint64_t result = 0;
    if (!p || p == end) {
        return -1;
    }
    *negative = *p == '-';
    if (*p == '-' || *p == '+') {
        p++;
        if (p == end) {
            return -1;
        }
    }
    for (; p < end; p++) {
        const unsigned digit = (unsigned)(unsigned char)*p - '0';
        if (digit > 9 || result > (~(uint64_t)0 - digit) / 10) {
            return -1;
        }
        result = result * 10 + digit;
    }
    *value = result;
    return 0;
}

int tfsxml_to_uint64(const tfsxml_string* v, uint64_t* result) {
    uint64_t value;
    int negative;
    if (tfsxml_get_integer(v, &value, &negative) || (negative && value)) {
        return -1;
    }
    *result = value;
    return 0;
}

int tfsxml_to_int64(const tfsxml_string* v, int64_t* result) {
    const uint64_t max = ~(uint64_t)0 >> 1;
    uint64_t value;
    int negative;
    if (tfsxml_get_integer(v, &value, &negative) || value > max + (negative ? 1 : 0)) {
        return -1;
    }
    *result = negative && value ? -(int64_t)(value - 1) - 1 : (int64_t)value;
    return 0;
}

/* Operations on double are exact only if they are not done with a higher precision */
#if (defined(__FLT_EVAL_METHOD__) && __FLT_EVAL_METHOD__ != 0) || defined(_M_IX86)
    #define TFSXML_EXACT_DOUBLE 0
#else
    #define TFSXML_EXACT_DOUBLE 1
#endif

/* Enough digits for a correct rounding: the middle of 2 consecutive values has at most 768 digits, and some strtod ignore the next ones */
#define TFSXML_DIGITS 768

/* digits is not empty and does not start with 0 */
static double tfsxml_make_double(char* digits, unsigned count, long exponent) {
#ifndef TFSXML_NO_LIBC
    /* No decimal separator, so it does not depend on the locale */
    char* p = digits + count;
    unsigned long value = (unsigned long)(exponent < 0 ? -exponent : exponent);
    unsigned long divisor = 100000;
    *p++ = 'e';
    *p++ = exponent < 0 ? '-' : '+';
    for (; divisor; divisor /= 10) {
        *p++ = (char)('0' + value / divisor % 10);
    }
    *p = '\0';
    return strtod(digits, NULL);
#else
    /* Not always the nearest value (difference on the last digits) */
    double result = 0, power = 10;
    unsigned long value = (unsigned long)(exponent < 0 ? -exponent : exponent);
    unsigned i;
    for (i = 0; i < count; i++) {
        if (i < 19) {
            result = result * 10 + (digits[i] - '0');
        }
        else {
            exponent++;
        }
    }
    if (exponent < -290) {
        /* 10^-exponent may be too big */
        result /= 1e290;
        exponent += 290;
    }
    for (value = (unsigned long)(exponent < 0 ? -exponent : exponent); value; value >>= 1) {
        if (value & 1) {
            result = exponent < 0 ? result / power : result * power;
        }
        if (value > 1) {
            power *= power;
        }
    }
    return result;
#endif
}

#if TFSXML_EXACT_DOUBLE
/* Same as 10^n, n is the count of digits after the decimal separator, or the exponent */
static const double tfsxml_powers[] = {
    1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
    1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
};

/* Most of numbers: at most 19 digits and no exponent. Return 0 if it is something else (it may be valid) */
static int tfsxml_to_double_fast(const char* p, const char* end, double* result) {
    uint64_t mantissa = 0;
    const char* dot;
    unsigned digit, count = 0;
    const int negative = *p == '-';
    double value;
    p += negative;
    if (end - p > 20 || p == end) {
        return 0;
    }
    dot = p;
    while (p < end && (digit = (unsigned)(unsigned char)*p - '0') <= 9) {
        mantissa = mantissa * 10 + digit;
        p++;
    }
    if (p == dot) {
        return 0;
    }
    if (p < end) {
        if (*p != '.') {
            return 0;
        }
        dot = ++p;
        while (p < end && (digit = (unsigned)(unsigned char)*p - '0') <= 9) {
            mantissa = mantissa * 10 + digit;
            p++;
        }
        count = (unsigned)(p - dot);
    }
    else if (end - dot > 19) {
        return 0;
    }
    if (p < end || mantissa >> 53) {
        return 0;
    }
    value = (double)mantissa;
    if (count) {
        value /= tfsxml_powers[count];
    }
    *result = negative ? -value : value;
    return 1;
}
#endif

int tfsxml_to_double(const tfsxml_string* v, double* result) {
#if TFSXML_EXACT_DOUBLE
    uint64_t mantissa = 0;
#endif
    char small[64];
    const char* end;
    const char* p = tfsxml_number_text(v, small, sizeof(small), &end);
    const char* start;
    const char* first = NULL; /* First digit which is not 0 */
    const char* last;
    const char* dot = NULL;
    unsigned count = 0; /* Digits from the first one which is not 0 */
    long exponent = 0;
    double value;
    int negative;
    if (!p || p == end || end - p > 100000000) {
        return -1;
    }
#if TFSXML_EXACT_DOUBLE
    if (tfsxml_to_double_fast(p, end, result)) {
        return 0;
    }
#endif
    negative = *p == '-';
    if (*p == '-' || *p == '+') {
        p++;
    }

    /* Digits */
    for (start = p; p < end; p++) {
        const unsigned digit = (unsigned)(unsigned char)*p - '0';
        if (digit <= 9) {
            if (digit || first) {
                if (!first) {
                    first = p;
                }
#if TFSXML_EXACT_DOUBLE
                if (count < 19) {
                    mantissa = mantissa * 10 + digit;
                }
#endif
                count++;
            }
        }
        else if (*p == '.' && !dot) {
            dot = p;
        }
        else {
            break;
        }
    }
    last = p;
    if (last - start == (dot ? 1 : 0)) {
        return -1; /* No digit */
    }

    /* Exponent, limited to a value which is enough for having 0 or a too big number whatever are the digits */
    if (p < end) {
        int exponent_negative;
        const long limit = (long)(last - start) + 1000;
        if (*p != 'e' && *p != 'E') {
            return -1;
        }
        p++;
        exponent_negative = p < end && *p == '-';
        if (p < end && (*p == '-' || *p == '+')) {
            p++;
        }
        if (p == end) {
            return -1;
        }
        for (; p < end; p++) {
            if (*p < '0' || *p > '9') {
                return -1;
            }
            if (exponent < limit) {
                exponent = exponent * 10 + (*p - '0');
            }
        }
        if (exponent > limit) {
            exponent = limit;
        }
        if (exponent_negative) {
            exponent = -exponent;
        }
    }
    if (dot) {
        exponent -= (long)(last - dot) - 1;
    }

    if (!first) {
        value = 0;
    }
#if TFSXML_EXACT_DOUBLE
    else if (count <= 19 && !(mantissa >> 53) && exponent >= -22 && exponent <= 22) {
        value = (double)mantissa;
        value = exponent < 0 ? value / tfsxml_powers[-exponent] : value * tfsxml_powers[exponent];
    }
#endif
    else if (exponent + (long)count > 400) {
        return -1; /* Too big */
    }
    else if (exponent + (long)count < -400) {
        value = 0;
    }
    else {
        char digits[TFSXML_DIGITS + 10];
        unsigned i = 0;
        exponent += (long)count;
        for (p = first; p < last; p++) {
            if (*p == '.') {
                continue;
            }
            if (i < TFSXML_DIGITS) {
                digits[i++] = *p;
            }
            else if (*p != '0') {
                /* A bit higher than the kept digits, which must not be seen as the exact middle of 2 values */
                if (digits[i - 1] == '0' || digits[i - 1] == '5') {
                    digits[i - 1]++;
                }
                break;
            }
        }
        value = tfsxml_make_double(digits, i, exponent - (long)i);
        if (value > DBL_MAX) {
            return -1;
        }
    }
    *result = negative ? -value : value;
    return 0;
}

int tfsxml_to_bool(const tfsxml_string* v, int* result) {
    char small[64];
    const char* end;
    const char* p = tfsxml_number_text(v, small, sizeof(small), &end);
    tfsxml_string text;
    if (!p) {
        return -1;
    }
    text.buf = p;
    text.len = (unsigned)(end - p);
    text.flags = 0;
    if (tfsxml_equal(text, "true") || tfsxml_equal(text, "1")) {
        *result = 1;
        return 0;
    }
    if (tfsxml_equal(text, "false") || tfsxml_equal(text, "0")) {
        *result = 0;
        return 0;
    }
    return -1;
}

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

#include "tfsjson.h"
#include <float.h>
#include <stddef.h>
#ifndef TFSJSON_NO_LIBC
    #include <stdlib.h>
    #include <string.h>
#endif

/*
 * priv flags :
 * 0: an element was announced by tfsjson_next, its value is not consumed
 * 1: an element was consumed at the current level, a comma is expected before the next one
 * 2: skipping is in progress and is inside a string
 * 3-25: skipping is in progress, count of brackets to close
 * 26-31: types of the last entered elements (1 for an array, 0 for an object), the last one is the lowest bit,
 *        the highest set bit is not a type but the end of the list (types of the other ones are forgotten)
 *
 * If bits 0 and 1 are both set, more data is needed for a long item (not consumed): bits 2-25 are the length already checked
 * and what is at this position (enum tfsjson_resume_kind)
 *
 * priv depth:
 * 0: no more data after the buffer (tfsjson_finish)
 * 1-10: count of entered elements
 */
#define TFSJSON_FLAG_IS_PENDING     (1U << 0)
#define TFSJSON_FLAG_NEED_COMMA     (1U << 1)
#define TFSJSON_FLAG_IS_IN_STRING   (1U << 2)
#define TFSJSON_SKIP_ONE            (1U << 3)
#define TFSJSON_SKIP_MASK           (0x7FFFFFU << 3)
#define TFSJSON_TYPES_ONE           (1U << 26)
#define TFSJSON_TYPES_MASK          (0x3FU << 26)
#define TFSJSON_TYPES_LAST          (1U << 31)

#define TFSJSON_FINISHED            1U
#define TFSJSON_DEPTH_ONE           2U
#define TFSJSON_DEPTH_MAX           (1023U * TFSJSON_DEPTH_ONE)

#define TFSJSON_IS_SKIPPING         (TFSJSON_FLAG_IS_IN_STRING | TFSJSON_SKIP_MASK)
#define TFSJSON_IS_RESUMING         (TFSJSON_FLAG_IS_PENDING | TFSJSON_FLAG_NEED_COMMA)

#define TFSJSON_CHECKED_OFFSET      2
#define TFSJSON_CHECKED_MASK        (0xFFFFFFU << TFSJSON_CHECKED_OFFSET)
#define TFSJSON_CHECKED_NAME        (1U << 23) /* Else a value */
#define TFSJSON_CHECKED_BITS_VALUE  18
#define TFSJSON_CHECKED_BITS_NAME   17

/* Items with a length lower than 1 << TFSJSON_RESUME_LOG are parsed again from their start */
#ifndef TFSJSON_RESUME_LOG
    #define TFSJSON_RESUME_LOG 12
#endif
#define TFSJSON_CHECKED_LOGS        20

/* What is at the position to resume from */
enum tfsjson_resume_kind {
    tfsjson_resume_value,  /* tfsjson_value: string or number */
    tfsjson_resume_name,   /* tfsjson_next: name */
    tfsjson_resume_before, /* tfsjson_next: spaces before the colon */
    tfsjson_resume_after,  /* tfsjson_next: spaces after the colon */
    tfsjson_resume_none
};

/* Functions used only when data is missing must not slow down the other ones */
#if defined(__GNUC__)
    #define TFSJSON_NOINLINE __attribute__((noinline, cold))
#elif defined(_MSC_VER)
    #define TFSJSON_NOINLINE __declspec(noinline)
#else
    #define TFSJSON_NOINLINE
#endif

/*
 * name / value flags :
 * 0: must be decoded
 * 1-3: type
 */
#define TFSJSON_FLAG_MUST_BE_DECODED TFSJSON_ENCODED

#define tfsjson_is_space(c) ((c) == ' ' || (c) == '\n' || (c) == '\r' || (c) == '\t')

static void tfsjson_next_char(tfsjson_parser* priv) {
    priv->buf++;
    priv->len--;
}

static void tfsjson_move(tfsjson_parser* priv, const char* p) {
    priv->len -= (unsigned)(p - priv->buf);
    priv->buf = p;
}

/* Words of 8 bytes: several characters are searched in 8 bytes at once, without branch on each byte
 * Used only if it is fast: 64-bit little endian processors, and a compiler known for replacing memcpy() by a single load */
#if !defined(TFSJSON_NO_WORD) && !defined(TFSJSON_NO_LIBC) && ((defined(__GNUC__) && defined(__LP64__) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__) \
    || (defined(__GNUC__) && defined(_WIN64)) || (defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))))
    #define TFSJSON_WORD
    #if defined(__GNUC__)
        #define tfsjson_first_bit(mask) ((unsigned)__builtin_ctzll(mask))
    #else
        #include <intrin.h>
        static __forceinline unsigned tfsjson_first_bit(uint64_t mask) {
            unsigned long i;
            _BitScanForward64(&i, mask);
            return (unsigned)i;
        }
    #endif
    /* The highest bit of a byte is set if the byte is c (or is less than c, c <= 0x80). Bytes after the first one found may be wrong */
    #define TFSJSON_ALL(c)      (~(uint64_t)0 / 0xFF * (unsigned char)(c))
    #define TFSJSON_ZERO(x)     (((x) - TFSJSON_ALL(1)) & ~(x) & TFSJSON_ALL(0x80))
    #define TFSJSON_EQUAL(x, c) TFSJSON_ZERO((x) ^ TFSJSON_ALL(c))
    #define TFSJSON_LESS(x, c)  (((x) - TFSJSON_ALL(c)) & ~(x) & TFSJSON_ALL(0x80))
#endif

/* Blocks: 16 bytes with SSE2 or NEON, available with all the x86-64 or ARM64 processors, else words of 8 bytes
 * A mask is not 0 if a byte is found, TFSJSON_FIRST() is the position of the first one */
#if defined(TFSJSON_WORD) && !defined(TFSJSON_NO_SSE2) && (defined(__SSE2__) || (defined(_M_X64) && !defined(_M_ARM64EC)))
    #define TFSJSON_SSE2
    #include <emmintrin.h>
    typedef __m128i tfsjson_block;
    typedef unsigned tfsjson_mask;
    #define TFSJSON_LOAD(x, p)        ((x) = _mm_loadu_si128((const __m128i*)(const void*)(p)))
    #define TFSJSON_FIND(x, c)        ((unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(x, _mm_set1_epi8(c))))
    #define TFSJSON_FIND_OTHER(x, c)  (TFSJSON_FIND(x, c) ^ 0xFFFF)
    #define TFSJSON_FIND_CONTROL(x)   ((unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_min_epu8(x, _mm_set1_epi8(' ')), x))) /* Or a space */
    #define TFSJSON_FIRST(mask)       tfsjson_first_bit(mask)
#elif defined(TFSJSON_WORD) && !defined(TFSJSON_NO_NEON) && ((defined(__aarch64__) && defined(__ARM_NEON)) || (defined(_MSC_VER) && defined(_M_ARM64)))
    #define TFSJSON_NEON
    #include <arm_neon.h>
    typedef uint8x16_t tfsjson_block;
    typedef uint64_t tfsjson_mask; /* 4 bits per byte */
    #define TFSJSON_MASK(x)           vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(x), 4)), 0)
    #define TFSJSON_LOAD(x, p)        ((x) = vld1q_u8((const unsigned char*)(p)))
    #define TFSJSON_FIND(x, c)        TFSJSON_MASK(vceqq_u8(x, vdupq_n_u8((unsigned char)(c))))
    #define TFSJSON_FIND_OTHER(x, c)  (~TFSJSON_FIND(x, c))
    #define TFSJSON_FIND_CONTROL(x)   TFSJSON_MASK(vcleq_u8(x, vdupq_n_u8(' '))) /* Or a space */
    #define TFSJSON_FIRST(mask)       (tfsjson_first_bit(mask) >> 2)
#elif defined(TFSJSON_WORD)
    typedef uint64_t tfsjson_block;
    typedef uint64_t tfsjson_mask;
    #define TFSJSON_LOAD(x, p)        memcpy(&(x), p, 8)
    #define TFSJSON_FIND(x, c)        TFSJSON_EQUAL(x, c)
    #define TFSJSON_FIND_OTHER(x, c)  ((x) ^ TFSJSON_ALL(c))
    #define TFSJSON_FIND_CONTROL(x)   TFSJSON_LESS(x, ' ' + 1)
    #define TFSJSON_FIRST(mask)       (tfsjson_first_bit(mask) >> 3)
#endif
#if defined(TFSJSON_SSE2) || defined(TFSJSON_NEON)
    #define TFSJSON_BLOCK_16
#endif
#ifdef TFSJSON_WORD
    #define TFSJSON_BLOCK_SIZE        ((int)sizeof(tfsjson_block))
#endif

/* AVX2 (32 bytes) for long contents only, short ones are faster with SSE2
 * Used if the processor has it, this is checked at runtime. Else the content is handled only by the SSE2 code, with same results */
#if defined(TFSJSON_SSE2) && !defined(TFSJSON_NO_AVX2)
    #if defined(__AVX2__)
        #define TFSJSON_AVX2
        #define tfsjson_has_avx2() 1
    #elif defined(__GNUC__) && ((defined(__clang__) && __clang_major__ >= 4) || (!defined(__clang__) && __GNUC__ >= 8))
        #define TFSJSON_AVX2 __attribute__((target("avx2")))
        #include <cpuid.h>
        #define tfsjson_cpuid(info, leaf) __cpuid_count(leaf, 0, info[0], info[1], info[2], info[3])
        #define tfsjson_get(known)        __atomic_load_n(&known, __ATOMIC_RELAXED)
        #define tfsjson_set(known, value) __atomic_store_n(&known, value, __ATOMIC_RELAXED)
        static unsigned tfsjson_xgetbv(void) {
            unsigned low, high;
            __asm__ __volatile__("xgetbv" : "=a"(low), "=d"(high) : "c"(0));
            (void)high;
            return low;
        }
    #elif defined(_MSC_VER) && !defined(__clang__)
        #define TFSJSON_AVX2
        #define tfsjson_cpuid(info, leaf) __cpuidex((int*)info, leaf, 0)
        #define tfsjson_get(known)        (*(volatile int*)&known)
        #define tfsjson_set(known, value) (*(volatile int*)&known = value)
        #define tfsjson_xgetbv()          ((unsigned)_xgetbv(0))
    #endif
#endif
#if defined(TFSJSON_AVX2) && !defined(tfsjson_has_avx2)
/* The compilers provide a function for that, but it is bigger than the whole AVX2 code */
static int tfsjson_has_avx2(void) {
    static int known = 0; /* 1: no, 2: yes. Several threads may set it, to the same value */
    int result = tfsjson_get(known);
    if (!result) {
        unsigned info[4];
        result = 1;
        tfsjson_cpuid(info, 0);
        if (info[0] >= 7) {
            tfsjson_cpuid(info, 1);
            if ((info[2] & 0x18000000) == 0x18000000 && (tfsjson_xgetbv() & 6) == 6) { /* AVX, and its registers are saved by the system */
                tfsjson_cpuid(info, 7);
                if (info[1] & 0x20) {
                    result = 2;
                }
            }
        }
        tfsjson_set(known, result);
    }
    return result == 2;
}
#endif
#ifdef TFSJSON_AVX2
#include <immintrin.h>
#define TFSJSON_LOAD_32(p)    _mm256_loadu_si256((const __m256i*)(const void*)(p))
#define TFSJSON_FIND_32(x, c) ((unsigned)_mm256_movemask_epi8(_mm256_cmpeq_epi8(x, c)))

/* First a or b in [p, end), or a position without them before it and less than 32 bytes before the end */
TFSJSON_AVX2 static const char* tfsjson_find_avx2(const char* p, const char* end, char a, char b) {
    const __m256i all_a = _mm256_set1_epi8(a), all_b = _mm256_set1_epi8(b);
    for (; end - p >= 32; p += 32) {
        const __m256i x = TFSJSON_LOAD_32(p);
        const unsigned found = TFSJSON_FIND_32(x, all_a) | TFSJSON_FIND_32(x, all_b);
        if (found) {
            return p + tfsjson_first_bit(found);
        }
    }
    return p;
}

/* Same, and copy in out what is before the returned position. At least end - p bytes are available in out */
TFSJSON_AVX2 static const char* tfsjson_copy_avx2(char* out, const char* p, const char* end, char a, char b) {
    const __m256i all_a = _mm256_set1_epi8(a), all_b = _mm256_set1_epi8(b);
    for (; end - p >= 32; p += 32, out += 32) {
        const __m256i x = TFSJSON_LOAD_32(p);
        const unsigned found = TFSJSON_FIND_32(x, all_a) | TFSJSON_FIND_32(x, all_b);
        _mm256_storeu_si256((__m256i*)(void*)out, x);
        if (found) {
            return p + tfsjson_first_bit(found);
        }
    }
    return p;
}
#endif

#if defined(__GNUC__)
    #define TFSJSON_INLINE __inline__ __attribute__((always_inline))
#elif defined(_MSC_VER)
    #define TFSJSON_INLINE __forceinline
#else
    #define TFSJSON_INLINE
#endif

/* Functions handling all the cases, called if the short code for the most usual ones is not enough. They must not slow down this short code */
#if !defined(TFSJSON_WORD)
    #define TFSJSON_GENERIC /* No short code */
#elif defined(__GNUC__)
    #define TFSJSON_GENERIC __attribute__((noinline))
#else
    #define TFSJSON_GENERIC __declspec(noinline)
#endif

/* First character which is not a whitespace in [p, end), end if not found */
static const char* tfsjson_skip_spaces(const char* p, const char* end) {
    if (p < end && (unsigned char)*p > ' ') {
        return p;
    }
#ifdef TFSJSON_WORD
    /* A line feed followed by an indentation is usual */
    if (p < end && tfsjson_is_space(*p)) {
        p++;
        while (end - p >= TFSJSON_BLOCK_SIZE) {
            tfsjson_block x;
            tfsjson_mask found;
            TFSJSON_LOAD(x, p);
            found = TFSJSON_FIND_OTHER(x, ' ');
            if (found) {
                p += TFSJSON_FIRST(found);
                break;
            }
            p += TFSJSON_BLOCK_SIZE;
        }
    }
#endif
    while (p < end && (unsigned char)*p <= ' ' && tfsjson_is_space(*p)) {
        p++;
    }
    return p;
}

/* Type of a value from its first character, a table avoids branches which can not be predicted */
static tfsjson_type_t tfsjson_type_from_char(char c) {
    static const unsigned char types[256] = { /* tfsjson_type_t, the missing ones are 0 (TFSJSON_NONE) */
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0,
        4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 6, 0,
        0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0
    };
    return (tfsjson_type_t)types[(unsigned char)c];
}

/* First c in [p, end), NULL if not found
 * Searched characters are often near, the first bytes are tested before calling memchr() (faster for long content only) */
#ifndef TFSJSON_NEAR
    #define TFSJSON_NEAR 16
#endif
static const char* tfsjson_find(const char* p, const char* end, char c) {
#ifndef TFSJSON_NO_LIBC
#ifdef TFSJSON_WORD
    int i;
    if (p < end && *p == c) {
        return p;
    }
    for (i = 0; i < 4 && end - p >= TFSJSON_BLOCK_SIZE; i++, p += TFSJSON_BLOCK_SIZE) {
        tfsjson_block x;
        tfsjson_mask found;
        TFSJSON_LOAD(x, p);
        found = TFSJSON_FIND(x, c);
        if (found) {
            return p + TFSJSON_FIRST(found);
        }
    }
    {
#endif
    const char* near_end = end - p > TFSJSON_NEAR ? p + TFSJSON_NEAR : end;
    for (; p < near_end; p++) {
        if (*p == c) {
            return p;
        }
    }
#ifdef TFSJSON_WORD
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

/* 1 if the character at p is escaped (after an odd count of backslashes), begin is a position which is not escaped */
static int tfsjson_is_escaped(const char* begin, const char* p) {
    const char* q = p;
    while (q > begin && q[-1] == '\\') {
        q--;
    }
    return (int)((p - q) & 1);
}

/* Closing quote of a string, NULL if not found
 * begin is the start of the string (or a position which is not escaped), the search starts at p */
static const char* tfsjson_find_quote(const char* begin, const char* p, const char* end) {
    for (;;) {
        p = tfsjson_find(p, end, '"');
        if (!p || !tfsjson_is_escaped(begin, p)) {
            return p;
        }
        p++;
    }
}

/* The item at priv->buf is checked from start to length, more data is needed
 * The length is stored as a power of 2 and the bits following the highest one (18 bits for a value, 17 bits for a name), rounded down:
 * less than 1 / 100000 is checked again. No change if start is after the rounded length (previous position is kept) */
static TFSJSON_NOINLINE void tfsjson_suspend(tfsjson_parser* priv, unsigned start, unsigned length, int kind) {
    const unsigned bits = kind == tfsjson_resume_value ? TFSJSON_CHECKED_BITS_VALUE : TFSJSON_CHECKED_BITS_NAME;
    unsigned log = 0, code;
    while (log < 31 && length >> (log + 1)) {
        log++;
    }
    if (log < TFSJSON_RESUME_LOG) {
        return;
    }
    if (log >= TFSJSON_RESUME_LOG + TFSJSON_CHECKED_LOGS) {
        log = TFSJSON_RESUME_LOG + TFSJSON_CHECKED_LOGS - 1;
        length = (1U << log) - 1 + (1U << log);
    }
    if (log > bits) {
        length = length >> (log - bits) << (log - bits);
    }
    if (length < start) {
        return;
    }
    code = log > bits ? length >> (log - bits) : length << (bits - log);
    code = ((log - TFSJSON_RESUME_LOG) << bits) + (code & ((1U << bits) - 1));
    if (kind != tfsjson_resume_value) {
        code += TFSJSON_CHECKED_NAME + (((unsigned)(kind - tfsjson_resume_name) * TFSJSON_CHECKED_LOGS) << bits);
    }
    priv->flags &= ~TFSJSON_CHECKED_MASK;
    priv->flags |= TFSJSON_IS_RESUMING | (code << TFSJSON_CHECKED_OFFSET);
}

/* Forget the position to resume from (it must be stored again if needed), return it. Flags are the ones before tfsjson_suspend() */
static TFSJSON_NOINLINE unsigned tfsjson_resume_suspended(tfsjson_parser* priv, int* kind) {
    unsigned code = (priv->flags & TFSJSON_CHECKED_MASK) >> TFSJSON_CHECKED_OFFSET;
    unsigned bits = TFSJSON_CHECKED_BITS_VALUE, log, length;
    *kind = tfsjson_resume_value;
    priv->flags &= ~(TFSJSON_CHECKED_MASK | TFSJSON_FLAG_NEED_COMMA);
    if (code >= TFSJSON_CHECKED_NAME) {
        bits = TFSJSON_CHECKED_BITS_NAME;
        code -= TFSJSON_CHECKED_NAME;
        *kind = tfsjson_resume_name + (int)(code / ((unsigned)TFSJSON_CHECKED_LOGS << bits));
        code %= (unsigned)TFSJSON_CHECKED_LOGS << bits;
        priv->flags &= ~TFSJSON_FLAG_IS_PENDING;
    }
    log = (code >> bits) + TFSJSON_RESUME_LOG;
    length = (code & ((1U << bits) - 1)) | (1U << bits);
    length = log > bits ? length << (log - bits) : length >> (bits - log);
    return length <= priv->len ? length : 0;
}

static unsigned tfsjson_resume(tfsjson_parser* priv, int* kind) {
    *kind = tfsjson_resume_none;
    return (priv->flags & TFSJSON_IS_RESUMING) == TFSJSON_IS_RESUMING ? tfsjson_resume_suspended(priv, kind) : 0;
}

/* Check if the name at priv->buf, its colon and the first character of the value are available, starting at length (0 if not yet checked)
 * return 0 if they are, or if it is malformed or not a name, 1 if more data is needed */
static TFSJSON_NOINLINE int tfsjson_check_name(tfsjson_parser* priv, unsigned length, int kind) {
    const char* begin = priv->buf;
    const char* end = begin + priv->len;
    const char* p = begin + length;
    const char* q;
    if (!length) {
        p++;
        kind = tfsjson_resume_name;
    }
    if (kind == tfsjson_resume_name) {
        q = tfsjson_find_quote(begin + 1, p, end);
        tfsjson_suspend(priv, (unsigned)(p - begin), (unsigned)((q ? q : end) - begin), tfsjson_resume_name);
        if (!q) {
            return 1;
        }
        p = q + 1;
        kind = tfsjson_resume_before;
    }
    for (;;) {
        q = p;
        while (p < end && tfsjson_is_space(*p)) {
            p++;
        }
        tfsjson_suspend(priv, (unsigned)(q - begin), (unsigned)(p - begin), kind);
        if (p == end) {
            return 1;
        }
        if (kind == tfsjson_resume_after || *p != ':') {
            tfsjson_resume(priv, &kind);
            return 0;
        }
        p++;
        kind = tfsjson_resume_after;
    }
}

#ifdef TFSJSON_AVX2
/* Same as tfsjson_string_end, from the position p in a long string */
TFSJSON_AVX2 static const char* tfsjson_string_end_avx2(const char* p, const char* end, unsigned* flags) {
    for (;;) {
        p = tfsjson_find_avx2(p, end, '"', '\\');
        while (p < end && *p != '"' && *p != '\\') {
            p++;
        }
        if (p == end) {
            return NULL;
        }
        if (*p == '"') {
            return p;
        }
        *flags = TFSJSON_FLAG_MUST_BE_DECODED;
        if (end - p < 2) {
            return NULL;
        }
        p += 2;
    }
}
#endif

/* Closing quote of a string starting at begin (after the opening quote), NULL if not found
 * checked is the position from which the search is resumed, NULL if none. flags is set to TFSJSON_FLAG_MUST_BE_DECODED if there is an escape sequence, else 0 */
static const char* tfsjson_string_end(const char* begin, const char* end, const char* checked, unsigned* flags) {
    const char* q = begin;
    *flags = 0;

    if (!checked) {
        /* Most of strings are short and without escape sequence */
#ifdef TFSJSON_WORD
        while (end - q >= TFSJSON_BLOCK_SIZE) {
            tfsjson_block x;
            tfsjson_mask found;
            TFSJSON_LOAD(x, q);
            found = TFSJSON_FIND(x, '"') | TFSJSON_FIND(x, '\\');
            if (!found) {
                q += TFSJSON_BLOCK_SIZE;
#ifdef TFSJSON_AVX2
                if (q - begin >= 64 && tfsjson_has_avx2()) {
                    return tfsjson_string_end_avx2(q, end, flags); /* Nothing after it, so short strings do not have the cost of a call */
                }
#endif
                continue;
            }
            q += TFSJSON_FIRST(found);
            if (*q == '"') {
                return q;
            }
            *flags = TFSJSON_FLAG_MUST_BE_DECODED;
            if (end - q < 2) {
                return NULL;
            }
            q += 2;
        }
#endif
        {
            const char* near_end = end - q > 2 * TFSJSON_NEAR ? q + 2 * TFSJSON_NEAR : end;
            while (q < near_end && *q != '"' && *q != '\\') {
                q++;
            }
        }
        if (q < end && *q == '"') {
            return q;
        }
        checked = q;
    }
    q = tfsjson_find_quote(*flags ? checked : begin, checked, end);
    if (q && !*flags && tfsjson_find(begin, q, '\\')) {
        *flags = TFSJSON_FLAG_MUST_BE_DECODED;
    }
    return q;
}

#ifdef TFSJSON_BLOCK_16
/* Mask of the bytes which can not be in a number, in 16 bytes */
static TFSJSON_INLINE tfsjson_mask tfsjson_find_not_number(const char* p) {
    /* From "+" to "9", except "," and "/", or "e" or "E" */
#ifdef TFSJSON_NEON
    const uint8x16_t x = vld1q_u8((const unsigned char*)p);
    const uint8x16_t in_range = vcleq_u8(vsubq_u8(x, vdupq_n_u8('+')), vdupq_n_u8('9' - '+'));
    const uint8x16_t exponent = vceqq_u8(vorrq_u8(x, vdupq_n_u8(0x20)), vdupq_n_u8('e'));
    const uint8x16_t other = vorrq_u8(vceqq_u8(x, vdupq_n_u8(',')), vceqq_u8(x, vdupq_n_u8('/')));
    return ~TFSJSON_MASK(vbicq_u8(vorrq_u8(in_range, exponent), other));
#else
    const __m128i x = _mm_loadu_si128((const __m128i*)(const void*)p);
    const __m128i offset = _mm_sub_epi8(x, _mm_set1_epi8('+'));
    const unsigned in_range = (unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_min_epu8(offset, _mm_set1_epi8('9' - '+')), offset));
    const unsigned exponent = TFSJSON_FIND(_mm_or_si128(x, _mm_set1_epi8(0x20)), 'e');
    return ((in_range | exponent) & ~(TFSJSON_FIND(x, ',') | TFSJSON_FIND(x, '/'))) ^ 0xFFFF;
#endif
}
#endif

/* Get a number, a boolean or null. checked is the length of a number already checked, 0 if none */
static int tfsjson_get_literal(tfsjson_parser* priv, tfsjson_string* v, unsigned checked) {
    const char* expected = NULL;
    const char* p = priv->buf;
    const char* end = p + priv->len;

    switch (*p) {
        case 't': expected = "true"; break;
        case 'f': expected = "false"; break;
        case 'n': expected = "null"; break;
        default: {
        }
    }

    if (expected) {
        for (; *expected; expected++, p++) {
            if (p == end) {
                return 1;
            }
            if (*p != *expected) {
                return -1;
            }
        }
    }
    else {
        p += checked;
#ifdef TFSJSON_BLOCK_16
        while (end - p >= 16) {
            const tfsjson_mask found = tfsjson_find_not_number(p);
            if (found) {
                p += TFSJSON_FIRST(found);
                break;
            }
            p += 16;
        }
#endif
        while (p < end && ((*p >= '0' && *p <= '9') || *p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E')) {
            p++;
        }
        if (p == end && !(priv->depth & TFSJSON_FINISHED)) {
            return 1; /* The number may continue */
        }
    }
    v->buf = priv->buf;
    v->len = (unsigned)(p - priv->buf);
    v->flags = 0;
    tfsjson_move(priv, p);
    return 0;
}

#ifdef TFSJSON_BLOCK_16
/* Bit i is set if byte i of the 64 ones is c. fold is 0x20 if the case bit is ignored, else 0 */
static uint64_t tfsjson_find_in_64(const char* p, char c, char fold) {
#ifdef TFSJSON_NEON
    static const unsigned char bits[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
    const uint8x16_t all = vdupq_n_u8((unsigned char)c), folds = vdupq_n_u8((unsigned char)fold), bit = vld1q_u8(bits);
    const uint8x16_t x0 = vandq_u8(vceqq_u8(vorrq_u8(vld1q_u8((const unsigned char*)p), folds), all), bit);
    const uint8x16_t x1 = vandq_u8(vceqq_u8(vorrq_u8(vld1q_u8((const unsigned char*)p + 16), folds), all), bit);
    const uint8x16_t x2 = vandq_u8(vceqq_u8(vorrq_u8(vld1q_u8((const unsigned char*)p + 32), folds), all), bit);
    const uint8x16_t x3 = vandq_u8(vceqq_u8(vorrq_u8(vld1q_u8((const unsigned char*)p + 48), folds), all), bit);
    const uint8x16_t sum = vpaddq_u8(vpaddq_u8(x0, x1), vpaddq_u8(x2, x3));
    return vgetq_lane_u64(vreinterpretq_u64_u8(vpaddq_u8(sum, sum)), 0);
#else
    uint64_t result = 0;
    int i;
    for (i = 48; i >= 0; i -= 16) {
        __m128i x = _mm_loadu_si128((const __m128i*)(const void*)(p + i));
        x = _mm_or_si128(x, _mm_set1_epi8(fold));
        result = result << 16 | (unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(x, _mm_set1_epi8(c)));
    }
    return result;
#endif
}

static unsigned tfsjson_count_bits(uint64_t x) {
    x -= (x >> 1) & TFSJSON_ALL(0x55);
    x = (x & TFSJSON_ALL(0x33)) + ((x >> 2) & TFSJSON_ALL(0x33));
    return (unsigned)((((x + (x >> 4)) & TFSJSON_ALL(0x0F)) * TFSJSON_ALL(1)) >> 56);
}

/* Skip of the content by 64 bytes, without branch depending on the place of the quotes and brackets (same method as simdjson)
 * Stops after the last bracket to close, before 64 bytes having a backslash outside a string, and in long strings */
typedef struct tfsjson_skip_state {
    uint64_t in_string; /* All bits are set if the next byte is in a string */
    uint64_t escaped;   /* The first byte is escaped by the last one of the previous block */
    unsigned level;
    unsigned count;     /* Blocks without quote in a string */
} tfsjson_skip_state;

/* One block, from the place of the characters. Return the count of bytes to skip, less than 64 if it is the end, or 65 for stopping before the block */
static TFSJSON_INLINE unsigned tfsjson_skip_64(tfsjson_skip_state* s, uint64_t quotes, uint64_t backslashes, uint64_t opened, uint64_t closed) {
    uint64_t next_escaped = 0, inside;
    unsigned closed_count;
    if (backslashes | s->escaped) {
        /* Bytes escaped, i.e. after an odd count of backslashes */
        uint64_t rest = backslashes & ~s->escaped, all = s->escaped;
        while (rest) {
            const uint64_t lowest = rest & (~rest + 1);
            all |= lowest << 1;
            next_escaped = lowest >> 63;
            rest &= ~(lowest | lowest << 1);
        }
        quotes &= ~all;
    }
    s->count = s->in_string && !quotes ? s->count + 1 : 0;

    /* Bytes after an odd count of quotes */
    inside = quotes;
    inside ^= inside << 1;
    inside ^= inside << 2;
    inside ^= inside << 4;
    inside ^= inside << 8;
    inside ^= inside << 16;
    inside ^= inside << 32;
    inside ^= s->in_string;

    if ((backslashes & ~inside) || s->level > TFSJSON_SKIP_MASK / TFSJSON_SKIP_ONE - 64) {
        return 65;
    }
    opened &= ~inside;
    closed &= ~inside;
    closed_count = tfsjson_count_bits(closed);
    if (closed_count >= s->level) {
        /* The last bracket to close may be here */
        uint64_t brackets = opened | closed;
        unsigned current = s->level;
        while (brackets) {
            const uint64_t lowest = brackets & (~brackets + 1);
            if (lowest & opened) {
                current++;
            }
            else if (!--current) {
                s->level = 0;
                s->in_string = 0;
                s->escaped = 0;
                return tfsjson_first_bit(lowest) + 1;
            }
            brackets ^= lowest;
        }
    }
    s->level += tfsjson_count_bits(opened) - closed_count;
    s->in_string = inside >> 63 ? ~(uint64_t)0 : 0;
    s->escaped = next_escaped;
    return 64;
}

#ifdef TFSJSON_AVX2
TFSJSON_AVX2 static const char* tfsjson_skip_avx2(const char* p, const char* end, tfsjson_skip_state* state) {
    const __m256i quote = _mm256_set1_epi8('"'), backslash = _mm256_set1_epi8('\\');
    const __m256i open = _mm256_set1_epi8('{'), close = _mm256_set1_epi8('}'), fold = _mm256_set1_epi8(0x20);
    tfsjson_skip_state s = *state;
    while (end - p >= 64 && s.count < 2 && s.level) {
        const __m256i x = TFSJSON_LOAD_32(p), y = TFSJSON_LOAD_32(p + 32);
        const __m256i x_fold = _mm256_or_si256(x, fold), y_fold = _mm256_or_si256(y, fold);
        const unsigned skipped = tfsjson_skip_64(&s,
            (uint64_t)TFSJSON_FIND_32(y, quote) << 32 | TFSJSON_FIND_32(x, quote),
            (uint64_t)TFSJSON_FIND_32(y, backslash) << 32 | TFSJSON_FIND_32(x, backslash),
            (uint64_t)TFSJSON_FIND_32(y_fold, open) << 32 | TFSJSON_FIND_32(x_fold, open),
            (uint64_t)TFSJSON_FIND_32(y_fold, close) << 32 | TFSJSON_FIND_32(x_fold, close));
        if (skipped > 64) {
            break;
        }
        p += skipped;
    }
    *state = s;
    return p;
}
#endif

static const char* tfsjson_skip_words(const char* p, const char* end, unsigned* flags) {
    tfsjson_skip_state s;
    s.in_string = (*flags & TFSJSON_FLAG_IS_IN_STRING) ? ~(uint64_t)0 : 0;
    s.escaped = 0;
    s.level = (*flags & TFSJSON_SKIP_MASK) / TFSJSON_SKIP_ONE;
    s.count = 0;
#ifdef TFSJSON_AVX2
    if (tfsjson_has_avx2()) {
        p = tfsjson_skip_avx2(p, end, &s);
    }
    else
#endif
    while (end - p >= 64 && s.count < 2 && s.level) {
        const unsigned skipped = tfsjson_skip_64(&s, tfsjson_find_in_64(p, '"', 0), tfsjson_find_in_64(p, '\\', 0),
            tfsjson_find_in_64(p, '{', 0x20), tfsjson_find_in_64(p, '}', 0x20)); /* 0x20: also "[" and "]" */
        if (skipped > 64) {
            break;
        }
        p += skipped;
    }
    if (s.escaped) {
        p--; /* Resume from the backslash */
    }
    *flags = (*flags & ~(unsigned)TFSJSON_IS_SKIPPING) | (s.level * TFSJSON_SKIP_ONE) | (s.in_string ? TFSJSON_FLAG_IS_IN_STRING : 0);
    return p;
}
#elif defined(TFSJSON_WORD)
    /* Same as TFSJSON_ZERO but right for all the bytes, and count of the bytes found */
    #define TFSJSON_ZEROS(x)    (~((((x) & TFSJSON_ALL(0x7F)) + TFSJSON_ALL(0x7F)) | (x)) & TFSJSON_ALL(0x80))
    #define TFSJSON_COUNT(mask) ((unsigned)((((mask) >> 7) * TFSJSON_ALL(1)) >> 56))

/* Skip of the content by words, without branch depending on the place of the quotes and brackets
 * Stops before a word which has the last bracket to close or a backslash, and in long strings */
static const char* tfsjson_skip_words(const char* p, const char* end, unsigned* flags) {
    uint64_t in_string = (*flags & TFSJSON_FLAG_IS_IN_STRING) ? TFSJSON_ALL(0x80) : 0;
    unsigned level = (*flags & TFSJSON_SKIP_MASK) / TFSJSON_SKIP_ONE;
    unsigned count = 0; /* Words without quote in a string */
    while (end - p >= 8 && count < 8) {
        uint64_t x, y, inside, opened, closed;
        unsigned closed_count;
        memcpy(&x, p, 8);
        if (TFSJSON_EQUAL(x, '\\')) {
            break;
        }

        /* Bytes after an odd count of quotes */
        y = x ^ TFSJSON_ALL('"');
        inside = TFSJSON_ZEROS(y);
        count = in_string && !inside ? count + 1 : 0;
        inside ^= inside << 8;
        inside ^= inside << 16;
        inside ^= inside << 32;
        inside ^= in_string;

        /* Brackets outside strings, 0x20: "[" and "{", "]" and "}" */
        x |= TFSJSON_ALL(0x20);
        y = x ^ TFSJSON_ALL('{');
        opened = TFSJSON_ZEROS(y) & ~inside;
        y = x ^ TFSJSON_ALL('}');
        closed = TFSJSON_ZEROS(y) & ~inside;
        closed_count = TFSJSON_COUNT(closed);
        if (closed_count >= level || level > TFSJSON_SKIP_MASK / TFSJSON_SKIP_ONE - 8) {
            break;
        }
        level += TFSJSON_COUNT(opened) - closed_count;
        in_string = inside >> 63 ? TFSJSON_ALL(0x80) : 0;
        p += 8;
    }
    *flags = (*flags & ~(unsigned)TFSJSON_IS_SKIPPING) | (level * TFSJSON_SKIP_ONE) | (in_string ? TFSJSON_FLAG_IS_IN_STRING : 0);
    return p;
}
#endif

/* Continue skipping until all brackets are closed */
static int tfsjson_skip_content(tfsjson_parser* priv) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    unsigned flags = priv->flags;
    int result = 0;

    while (flags & TFSJSON_IS_SKIPPING) {
#ifdef TFSJSON_WORD
        if (flags & TFSJSON_SKIP_MASK) {
            p = tfsjson_skip_words(p, end, &flags);
            if (!(flags & TFSJSON_IS_SKIPPING)) {
                break;
            }
        }
#endif
        if (flags & TFSJSON_FLAG_IS_IN_STRING) {
            const char* q = tfsjson_find_quote(p, p, end);
            if (!q) {
                p = end - tfsjson_is_escaped(p, end); /* The escaped character is not yet available */
                result = 1;
                break;
            }
            p = q + 1;
            flags &= ~TFSJSON_FLAG_IS_IN_STRING;
            continue;
        }
        while (p < end && *p != '"' && (*p | 0x20) != '{' && (*p | 0x20) != '}') { /* 0x20: also "[" and "]" */
            p++;
        }
        if (p == end) {
            result = 1;
            break;
        }
        if (*p == '"') {
            flags |= TFSJSON_FLAG_IS_IN_STRING;
        }
        else if ((*p | 0x20) == '}') {
            flags -= TFSJSON_SKIP_ONE;
        }
        else {
            if ((flags & TFSJSON_SKIP_MASK) == TFSJSON_SKIP_MASK) {
                result = -1; /* Too many levels */
                break;
            }
            flags += TFSJSON_SKIP_ONE;
        }
        p++;
    }
    tfsjson_move(priv, p);
    priv->flags = flags;
    return result;
}

/* The current level is finished */
static void tfsjson_leave_level(tfsjson_parser* priv) {
    unsigned types = (priv->flags & TFSJSON_TYPES_MASK) >> 1;
    if (types < TFSJSON_TYPES_ONE) {
        types = TFSJSON_TYPES_ONE; /* Type of the upper level is forgotten, it is known again with its next element */
    }
    priv->flags &= ~TFSJSON_TYPES_MASK;
    priv->flags |= (types & TFSJSON_TYPES_MASK) | TFSJSON_FLAG_NEED_COMMA;
    priv->depth -= TFSJSON_DEPTH_ONE;
}

/* Skip the value of the announced element */
static int tfsjson_skip_value(tfsjson_parser* priv) {
    int result;

    if (!(priv->flags & TFSJSON_IS_SKIPPING)) {
        switch (*priv->buf) {
            case '{':
            case '[': {
                priv->flags += TFSJSON_SKIP_ONE;
                tfsjson_next_char(priv);
                break;
            }
            case '"': {
                priv->flags |= TFSJSON_FLAG_IS_IN_STRING;
                tfsjson_next_char(priv);
                break;
            }
            default: {
                tfsjson_string v;
                int kind;
                result = tfsjson_value(priv, &v);
                tfsjson_resume(priv, &kind);
                if (result > 0 && *priv->buf != 't' && *priv->buf != 'f' && *priv->buf != 'n') {
                    tfsjson_move(priv, priv->buf + priv->len - 1); /* Number, only its last character is kept */
                }
                return result;
            }
        }
    }

    result = tfsjson_skip_content(priv);
    if (result) {
        return result;
    }
    priv->flags &= ~TFSJSON_FLAG_IS_PENDING;
    priv->flags |= TFSJSON_FLAG_NEED_COMMA;
    return 0;
}

int tfsjson_strcmp_charp(tfsjson_string a, const char* b) {
    /* Compare char per char and return the difference if chars are not equal */
    for (; a.len && *b; a.buf++, a.len--, b++) {
        int c = (unsigned char)*a.buf - (unsigned char)*b;
        if (c)
            return c;
    }

    if (*b)
        return -1; /* b is longer than a */
    return a.len ? 1 : 0; /* a is longer than b, or all equal */
}

int tfsjson_strncmp_charp(tfsjson_string a, const char* b, unsigned n) {
    for (; n && a.len && *b; a.buf++, a.len--, b++, n--) {
        int c = (unsigned char)*a.buf - (unsigned char)*b;
        if (c)
            return c;
    }

    if (!n)
        return 0;
    if (*b)
        return -1; /* b is longer than a */
    return a.len ? 1 : 0; /* a is longer than b, or all equal */
}

tfsjson_string tfsjson_strstr_charp(tfsjson_string a, const char* b) {
    /* Iterate string to be scanned */
    for (;; a.buf++, a.len--) {
        unsigned i = 0;
        /* Compare char per char */
        while (i < a.len && b[i] && a.buf[i] == b[i]) {
            i++;
        }
        if (!b[i]) {
            return a;
        }
        if (i == a.len) {
            break; /* The remaining content is too short */
        }
    }
    a.buf = NULL;
    a.len = 0;
    return a;
}

int tfsjson_init(tfsjson_parser* priv, const void* buf, unsigned len, unsigned version) {
    static const char bom[] = "\xEF\xBB\xBF";
    unsigned i;

    if (version != 0) {
        return -1;
    }

    priv->buf = (const char*)buf;
    priv->len = len;
    priv->flags = TFSJSON_TYPES_ONE;
    priv->depth = 0;

    /* BOM detection */
    for (i = 0; i < 3 && i < len && priv->buf[i] == bom[i]; i++) {
    }
    if (i == 3) {
        priv->buf += 3;
        priv->len -= 3;
    }
    else if (i == len) {
        return 1;
    }

    /* Start detection */
    tfsjson_move(priv, tfsjson_skip_spaces(priv->buf, priv->buf + priv->len));
    if (!priv->len) {
        return 1;
    }
    return tfsjson_type_from_char(*priv->buf) == TFSJSON_NONE ? -1 : 0;
}

int tfsjson_feed(tfsjson_parser* priv, const void* buf, unsigned len) {
    if (len < priv->len) {
        return -1; /* The part not yet consumed is missing */
    }
    priv->buf = (const char*)buf;
    priv->len = len;
    priv->depth &= ~TFSJSON_FINISHED;
    return 0;
}

int tfsjson_finish(tfsjson_parser* priv) {
    const char* p = priv->buf;
    const char* end = p + priv->len;
    priv->depth |= TFSJSON_FINISHED;
    if (priv->depth != TFSJSON_FINISHED || (priv->flags & (TFSJSON_FLAG_IS_PENDING | TFSJSON_IS_SKIPPING))) {
        return 1; /* A value is not finished */
    }
    while (p < end && tfsjson_is_space(*p)) {
        p++;
    }
    return p < end ? 1 : 0;
}

static TFSJSON_GENERIC int tfsjson_next_generic(tfsjson_parser* priv, tfsjson_string* n) {
    const char* p;
    const char* end;
    const char* name = NULL;
    unsigned name_len = 0, name_flags = 0;
    tfsjson_type_t type;
    unsigned types;

    n->buf = NULL;
    n->len = 0;
    n->flags = 0;

    if ((priv->flags & TFSJSON_IS_RESUMING) == TFSJSON_IS_RESUMING) {
        int kind;
        const unsigned checked = tfsjson_resume(priv, &kind);
        if (checked && kind != tfsjson_resume_value && tfsjson_check_name(priv, checked, kind)) {
            return 1;
        }
    }

    /* Skipping previous element, or finishing to leave the upper one, if needed */
    if (priv->flags & (TFSJSON_FLAG_IS_PENDING | TFSJSON_IS_SKIPPING)) {
        int result = (priv->flags & TFSJSON_FLAG_IS_PENDING) ? tfsjson_skip_value(priv) : tfsjson_leave(priv);
        if (result) {
            return result;
        }
    }

    /* No comma between root values */
    if (priv->depth < TFSJSON_DEPTH_ONE) {
        priv->flags &= ~TFSJSON_FLAG_NEED_COMMA;
    }

    end = priv->buf + priv->len;
    p = tfsjson_skip_spaces(priv->buf, end);

    /* Separator */
    if (p < end && *p == ',' && (priv->flags & TFSJSON_FLAG_NEED_COMMA)) {
        priv->flags &= ~TFSJSON_FLAG_NEED_COMMA;
        p = tfsjson_skip_spaces(p + 1, end);
        if (p == end) {
            tfsjson_move(priv, p);
            return 1;
        }
    }
    tfsjson_move(priv, p);
    if (p == end) {
        return priv->depth == TFSJSON_FINISHED ? -1 : 1; /* End of the content, or more data is needed */
    }

    /* End of the current level, whatever is the type of the bracket and even after a comma (same as when skipping) */
    types = priv->flags & TFSJSON_TYPES_MASK;
    if (*p == '}' || *p == ']') {
        n->buf = p;
        n->len = 1;
        tfsjson_next_char(priv);
        if (priv->depth >= TFSJSON_DEPTH_ONE) {
            tfsjson_leave_level(priv);
        }
        return -1;
    }

    if (priv->flags & TFSJSON_FLAG_NEED_COMMA) {
        return -1; /* Malformed */
    }

    /* Name, it is a string followed by a colon. If it is missing in an object, the element has no name */
    if (priv->depth >= TFSJSON_DEPTH_ONE && (types == TFSJSON_TYPES_ONE || !(types & TFSJSON_TYPES_ONE))) {
        const int is_object = types != TFSJSON_TYPES_ONE; /* Else not known */
        if (*p == '"') {
            const char* q = tfsjson_string_end(p + 1, end, NULL, &name_flags);
            const char* colon = q ? tfsjson_skip_spaces(q + 1, end) : end;
            const char* value = colon < end && *colon == ':' ? tfsjson_skip_spaces(colon + 1, end) : colon;
            if (value == end) {
                if (priv->len >> TFSJSON_RESUME_LOG) {
                    tfsjson_check_name(priv, 0, tfsjson_resume_name);
                }
                return 1;
            }
            if (value != colon) {
                name = p + 1;
                name_len = (unsigned)(q - name);
                p = value;
            }
        }
        if (!is_object) {
            /* The type of the current level is now known */
            types = (TFSJSON_TYPES_ONE << 1) | (name ? 0 : TFSJSON_TYPES_ONE);
        }
    }

    /* Value */
    type = tfsjson_type_from_char(*p);
    if (type == TFSJSON_NONE) {
        return -1; /* Malformed */
    }
    if (name) {
        n->buf = name;
        n->len = name_len;
        n->flags = name_flags;
        tfsjson_move(priv, p);
    }
    n->flags |= (unsigned)type << TFSJSON_TYPE_OFFSET;
    priv->flags = (priv->flags & ~TFSJSON_TYPES_MASK) | types | TFSJSON_FLAG_IS_PENDING;
    return 0;
}

int tfsjson_next(tfsjson_parser* priv, tfsjson_string* n) {
#ifdef TFSJSON_WORD
    /* Most usual case: the previous element is consumed, short indentation, short name without escape sequence */
    const char* p = priv->buf;
    const unsigned flags = priv->flags;
    const unsigned types = flags & TFSJSON_TYPES_MASK;
    if (priv->len >= 5 * (unsigned)TFSJSON_BLOCK_SIZE && !(flags & (TFSJSON_FLAG_IS_PENDING | TFSJSON_IS_SKIPPING))
        && priv->depth >= TFSJSON_DEPTH_ONE && types > TFSJSON_TYPES_ONE) {
        const char* name = NULL;
        unsigned name_len = 0;
        tfsjson_type_t type;
        tfsjson_block x;
        tfsjson_mask found;
        if (flags & TFSJSON_FLAG_NEED_COMMA) {
            if ((*p | 0x20) == '}') { /* 0x20: also "]" */
                n->buf = p;
                n->len = 1;
                n->flags = 0;
                tfsjson_next_char(priv);
                tfsjson_leave_level(priv);
                return -1;
            }
            if (*p != ',') {
                return tfsjson_next_generic(priv, n);
            }
            p++;
        }
        if (*p == '\n') {
            p++;
            TFSJSON_LOAD(x, p);
            found = TFSJSON_FIND_OTHER(x, ' ');
            p += found ? (int)TFSJSON_FIRST(found) : TFSJSON_BLOCK_SIZE;
        }
        else if (*p == ' ') {
            p++;
        }
        if (!(types & TFSJSON_TYPES_ONE)) {
            if (*p != '"') {
                return tfsjson_next_generic(priv, n);
            }
            name = ++p;
            TFSJSON_LOAD(x, p);
            found = TFSJSON_FIND(x, '"') | TFSJSON_FIND(x, '\\');
            if (!found) {
                return tfsjson_next_generic(priv, n);
            }
            name_len = TFSJSON_FIRST(found);
            p += name_len;
            if (p[0] != '"' || p[1] != ':') {
                return tfsjson_next_generic(priv, n);
            }
            p += 2;
            if (*p == ' ') {
                p++;
            }
        }
        type = tfsjson_type_from_char(*p);
        if (type != TFSJSON_NONE) {
            n->buf = name;
            n->len = name_len;
            n->flags = (unsigned)type << TFSJSON_TYPE_OFFSET;
            tfsjson_move(priv, p);
            priv->flags = (flags & ~TFSJSON_FLAG_NEED_COMMA) | TFSJSON_FLAG_IS_PENDING;
            return 0;
        }
    }
#endif
    return tfsjson_next_generic(priv, n);
}

static TFSJSON_GENERIC int tfsjson_value_generic(tfsjson_parser* priv, tfsjson_string* v) {
    int kind;
    const unsigned checked = tfsjson_resume(priv, &kind);
    tfsjson_type_t type;
    int result;

    /* Previous element must not be consumed, even partially */
    if (!(priv->flags & TFSJSON_FLAG_IS_PENDING) || (priv->flags & TFSJSON_IS_SKIPPING)) {
        return -1;
    }

    type = tfsjson_type_from_char(*priv->buf);
    switch (type) {
        case TFSJSON_OBJECT:
        case TFSJSON_ARRAY: {
            return -1; /* It must be entered, or skipped by the next call */
        }
        case TFSJSON_STRING: {
            unsigned flags;
            const char* begin = priv->buf + 1;
            const char* q = tfsjson_string_end(begin, priv->buf + priv->len, checked ? priv->buf + checked : NULL, &flags);
            if (!q) {
                tfsjson_suspend(priv, 1, priv->len, tfsjson_resume_value);
                return 1;
            }
            v->buf = begin;
            v->len = (unsigned)(q - begin);
            v->flags = flags | ((unsigned)TFSJSON_STRING << TFSJSON_TYPE_OFFSET);
            tfsjson_move(priv, q + 1);
            priv->flags = (priv->flags & ~TFSJSON_FLAG_IS_PENDING) | TFSJSON_FLAG_NEED_COMMA;
            return 0;
        }
        default: {
            result = tfsjson_get_literal(priv, v, checked);
        }
    }
    if (result) {
        if (result > 0 && type != TFSJSON_BOOLEAN && type != TFSJSON_NULL) {
            tfsjson_suspend(priv, 1, priv->len, tfsjson_resume_value);
        }
        return result;
    }

    v->flags |= (unsigned)type << TFSJSON_TYPE_OFFSET;
    priv->flags &= ~TFSJSON_FLAG_IS_PENDING;
    priv->flags |= TFSJSON_FLAG_NEED_COMMA;
    return 0;
}

int tfsjson_value(tfsjson_parser* priv, tfsjson_string* v) {
#ifdef TFSJSON_WORD
    /* Most usual cases: short string without escape sequence, short number */
    if ((priv->flags & (TFSJSON_IS_RESUMING | TFSJSON_IS_SKIPPING)) == TFSJSON_FLAG_IS_PENDING && priv->len > (unsigned)TFSJSON_BLOCK_SIZE) {
        const char* p = priv->buf;
        const char c = *p;
        if (c == '"') {
            tfsjson_block x;
            tfsjson_mask found;
            p++;
            TFSJSON_LOAD(x, p);
            found = TFSJSON_FIND(x, '"') | TFSJSON_FIND(x, '\\');
            if (found) {
                const unsigned len = TFSJSON_FIRST(found);
                if (p[len] == '"') {
                    v->buf = p;
                    v->len = len;
                    v->flags = (unsigned)TFSJSON_STRING << TFSJSON_TYPE_OFFSET;
                    tfsjson_move(priv, p + len + 1);
                    priv->flags = (priv->flags & ~TFSJSON_FLAG_IS_PENDING) | TFSJSON_FLAG_NEED_COMMA;
                    return 0;
                }
            }
        }
#ifdef TFSJSON_BLOCK_16
        else if ((c >= '0' && c <= '9') || c == '-') {
            const tfsjson_mask found = tfsjson_find_not_number(p);
            if (found) {
                v->buf = p;
                v->len = TFSJSON_FIRST(found);
                v->flags = (unsigned)TFSJSON_NUMBER << TFSJSON_TYPE_OFFSET;
                tfsjson_move(priv, p + v->len);
                priv->flags = (priv->flags & ~TFSJSON_FLAG_IS_PENDING) | TFSJSON_FLAG_NEED_COMMA;
                return 0;
            }
        }
#endif
    }
#endif
    return tfsjson_value_generic(priv, v);
}

int tfsjson_enter(tfsjson_parser* priv) {
    unsigned types;
    int kind;

    tfsjson_resume(priv, &kind);

    /* Previous element must not be consumed, even partially */
    if (!(priv->flags & TFSJSON_FLAG_IS_PENDING) || (priv->flags & TFSJSON_IS_SKIPPING)) {
        return -1;
    }

    if ((*priv->buf != '{' && *priv->buf != '[')
        || priv->depth >= TFSJSON_DEPTH_MAX) {
        return -1;
    }

    /* The oldest type is forgotten if there are too many ones */
    types = priv->flags & TFSJSON_TYPES_MASK;
    if (types & TFSJSON_TYPES_LAST) {
        types = (types & ~TFSJSON_TYPES_LAST) | (TFSJSON_TYPES_LAST >> 1);
    }
    types = (types << 1) | (*priv->buf == '[' ? TFSJSON_TYPES_ONE : 0);

    tfsjson_next_char(priv);
    priv->flags &= ~(TFSJSON_TYPES_MASK | TFSJSON_FLAG_IS_PENDING | TFSJSON_FLAG_NEED_COMMA);
    priv->flags |= types;
    priv->depth += TFSJSON_DEPTH_ONE;
    return 0;
}

int tfsjson_leave(tfsjson_parser* priv) {
    int result, kind;

    tfsjson_resume(priv, &kind);

    if (priv->depth < TFSJSON_DEPTH_ONE) {
        return -1; /* No entered element */
    }

    /* Start, else resuming. The value of an announced element is part of the content to skip */
    if ((priv->flags & TFSJSON_FLAG_IS_PENDING) || !(priv->flags & TFSJSON_IS_SKIPPING)) {
        if ((priv->flags & TFSJSON_SKIP_MASK) == TFSJSON_SKIP_MASK) {
            return -1; /* Too many levels */
        }
        priv->flags += TFSJSON_SKIP_ONE;
        priv->flags &= ~TFSJSON_FLAG_IS_PENDING;
    }
    result = tfsjson_skip_content(priv);
    if (result) {
        return result;
    }
    tfsjson_leave_level(priv);
    return 0;
}

tfsjson_type_t tfsjson_type(const tfsjson_string* v) {
    return (tfsjson_type_t)((v->flags >> TFSJSON_TYPE_OFFSET) & TFSJSON_TYPE_MASK);
}

/* Decode "\uXXXX", return -1 if it is not such sequence */
static long tfsjson_decode_u(const char* buf, unsigned len) {
    long value = 0;
    int i;

    if (len < 6 || buf[0] != '\\' || buf[1] != 'u') {
        return -1;
    }
    for (i = 2; i < 6; i++) {
        char c = buf[i];
        value <<= 4;
        if (c >= '0' && c <= '9')
            value |= c - '0';
        else if (c >= 'A' && c <= 'F')
            value |= c - ('A' - 10);
        else if (c >= 'a' && c <= 'f')
            value |= c - ('a' - 10);
        else
            return -1;
    }
    return value;
}

static unsigned tfsjson_encode_utf8(char* utf8, long value) {
    if (value < 0x0080) {
        utf8[0] = (char)value;
        return 1;
    }
    if (value < 0x0800) {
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

/* Decode the escape sequence at buf (len is at least 2) in utf8, return its decoded length, 0 if it is invalid (kept as is) */
static unsigned tfsjson_decode_escape(const char* buf, unsigned len, char* utf8, unsigned* escape_len) {
    unsigned utf8_len = 1;
    *escape_len = 2;
    switch (buf[1]) {
        case '"':
        case '\\':
        case '/': utf8[0] = buf[1]; break;
        case 'b': utf8[0] = '\b'; break;
        case 'f': utf8[0] = '\f'; break;
        case 'n': utf8[0] = '\n'; break;
        case 'r': utf8[0] = '\r'; break;
        case 't': utf8[0] = '\t'; break;
        default: {
            long value = tfsjson_decode_u(buf, len);
            if (value < 0) {
                utf8_len = 0; /* Invalid, kept as is */
                break;
            }
            *escape_len = 6;
            if (value >= 0xD800 && value < 0xE000) {
                /* Surrogates */
                long low = value < 0xDC00 ? tfsjson_decode_u(buf + 6, len - 6) : -1;
                if (low >= 0xDC00 && low < 0xE000) {
                    value = 0x10000 + ((value - 0xD800) << 10) + (low - 0xDC00);
                    *escape_len = 12;
                }
                else {
                    value = 0xFFFD;
                }
            }
            utf8_len = tfsjson_encode_utf8(utf8, value);
        }
    }
    return utf8_len;
}

void tfsjson_decode(void* s, const tfsjson_string* v, void (*func)(void*, const char*, unsigned)) {
    const char* buf = v->buf;
    const char* buf_begin = buf;
    unsigned len = v->len;

    if (!len) {
        return;
    }

    if (!(v->flags & TFSJSON_FLAG_MUST_BE_DECODED)) {
        func(s, buf, len);
        return;
    }

    while (len) {
        char utf8[4];
        unsigned utf8_len, escape_len;

#ifdef TFSJSON_WORD
        if (*buf != '\\' && len >= TFSJSON_BLOCK_SIZE) {
            tfsjson_block x;
            tfsjson_mask found;
            TFSJSON_LOAD(x, buf);
            found = TFSJSON_FIND(x, '\\');
            escape_len = found ? TFSJSON_FIRST(found) : TFSJSON_BLOCK_SIZE;
            buf += escape_len;
            len -= escape_len;
            continue;
        }
#endif
        if (*buf != '\\' || len < 2) {
            buf++;
            len--;
            continue;
        }

        utf8_len = tfsjson_decode_escape(buf, len, utf8, &escape_len);
        if (utf8_len) {
            if (buf != buf_begin) {
                func(s, buf_begin, (unsigned)(buf - buf_begin));
            }
            func(s, utf8, utf8_len);
            buf_begin = buf + escape_len;
        }
        buf += escape_len;
        len -= escape_len;
    }
    if (buf != buf_begin) {
        func(s, buf_begin, (unsigned)(buf - buf_begin));
    }
}

static void tfsjson_copy(char* out, const char* in, unsigned len) {
#ifdef TFSJSON_WORD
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

struct tfsjson_buffer {
    char*    buf;
    unsigned size;
    unsigned len;
};

static void tfsjson_buffer_append(void* s, const char* buf, unsigned len) {
    struct tfsjson_buffer* b = (struct tfsjson_buffer*)s;
    if (b->len < b->size) {
        tfsjson_copy(b->buf + b->len, buf, len < b->size - b->len ? len : b->size - b->len);
    }
    b->len += len;
}

#ifdef TFSJSON_WORD
/* Decode in a buffer having at least len + 1 bytes (the decoded content is never longer), copy and search are done at the same time */
static unsigned tfsjson_decode_direct(char* out, const char* p, unsigned len) {
    char* out_begin = out;
    const char* end = p + len;
#ifdef TFSJSON_AVX2
    const int is_long = len >= 128 && tfsjson_has_avx2();
#endif
    while (p < end) {
        unsigned utf8_len, escape_len;
#ifdef TFSJSON_AVX2
        if (is_long) {
            const char* q = tfsjson_copy_avx2(out, p, end, '\\', '\\');
            out += q - p;
            p = q;
        }
#endif
        while (end - p >= TFSJSON_BLOCK_SIZE) {
            tfsjson_block x;
            tfsjson_mask found;
            TFSJSON_LOAD(x, p);
            memcpy(out, &x, sizeof(x));
            found = TFSJSON_FIND(x, '\\');
            if (found) {
                p += TFSJSON_FIRST(found);
                out += TFSJSON_FIRST(found);
                break;
            }
            p += TFSJSON_BLOCK_SIZE;
            out += TFSJSON_BLOCK_SIZE;
        }
        while (p < end && *p != '\\') {
            *out++ = *p++;
        }
        if (end - p < 2) {
            if (p < end) {
                *out++ = *p;
            }
            break;
        }
        utf8_len = tfsjson_decode_escape(p, (unsigned)(end - p), out, &escape_len);
        if (!utf8_len) {
            out[0] = p[0]; /* Invalid, kept as is */
            out[1] = p[1];
            utf8_len = 2;
        }
        out += utf8_len;
        p += escape_len;
    }
    *out = '\0';
    return (unsigned)(out - out_begin);
}
#endif

unsigned tfsjson_decode_buffer(char* buf, unsigned size, const tfsjson_string* v) {
    struct tfsjson_buffer b;
    b.buf = buf;
    b.size = size;
    b.len = 0;
#ifdef TFSJSON_WORD
    if ((v->flags & TFSJSON_FLAG_MUST_BE_DECODED) && size > v->len) {
        return tfsjson_decode_direct(buf, v->buf, v->len);
    }
#endif
    if (!(v->flags & TFSJSON_FLAG_MUST_BE_DECODED)) {
        tfsjson_buffer_append(&b, v->buf, v->len);
    }
    else if (v->len) {
        tfsjson_decode(&b, v, tfsjson_buffer_append);
    }
    if (size) {
        buf[b.len < size ? b.len : size - 1] = '\0';
    }
    return b.len;
}

/* Comparison of decoded content */
struct tfsjson_compare {
    const char* expected; /* What remains to compare, NULL if different */
};

static void tfsjson_compare_append(void* s, const char* buf, unsigned len) {
    struct tfsjson_compare* c = (struct tfsjson_compare*)s;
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

int tfsjson_equal(tfsjson_string a, const char* b) {
    unsigned i;
    if (!a.buf) {
        return 0;
    }
    if (a.flags & TFSJSON_FLAG_MUST_BE_DECODED) {
        struct tfsjson_compare c;
        c.expected = b;
        tfsjson_decode(&c, &a, tfsjson_compare_append);
        return c.expected && !*c.expected;
    }
    for (i = 0; i < a.len; i++) {
        if (!b[i] || a.buf[i] != b[i]) {
            return 0;
        }
    }
    return !b[i];
}

/** -------------------------------------------------------------------------
        Conversion to numbers and booleans
------------------------------------------------------------------------- **/

/* Text without surrounding whitespaces, decoded in small if needed. Return NULL if it is not available */
static const char* tfsjson_number_text(const tfsjson_string* v, char* small, unsigned size, const char** end) {
    const char* p = v->buf;
    unsigned len = v->len;
    if (!p) {
        return NULL;
    }
    if (v->flags & TFSJSON_FLAG_MUST_BE_DECODED) {
        len = tfsjson_decode_buffer(small, size, v);
        if (len >= size) {
            return NULL; /* Too long for being a number having escaped characters */
        }
        p = small;
    }
    while (len && tfsjson_is_space(*p)) {
        p++;
        len--;
    }
    while (len && tfsjson_is_space(p[len - 1])) {
        len--;
    }
    *end = p + len;
    return p;
}

/* Absolute value of an integer and its sign */
static int tfsjson_get_integer(const tfsjson_string* v, uint64_t* value, int* negative) {
    char small[64];
    const char* end;
    const char* p = tfsjson_number_text(v, small, sizeof(small), &end);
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

int tfsjson_to_uint64(const tfsjson_string* v, uint64_t* result) {
    uint64_t value;
    int negative;
    if (tfsjson_get_integer(v, &value, &negative) || (negative && value)) {
        return -1;
    }
    *result = value;
    return 0;
}

int tfsjson_to_int64(const tfsjson_string* v, int64_t* result) {
    const uint64_t max = ~(uint64_t)0 >> 1;
    uint64_t value;
    int negative;
    if (tfsjson_get_integer(v, &value, &negative) || value > max + (negative ? 1 : 0)) {
        return -1;
    }
    *result = negative && value ? -(int64_t)(value - 1) - 1 : (int64_t)value;
    return 0;
}

/* Operations on double are exact only if they are not done with a higher precision */
#if (defined(__FLT_EVAL_METHOD__) && __FLT_EVAL_METHOD__ != 0) || defined(_M_IX86)
    #define TFSJSON_EXACT_DOUBLE 0
#else
    #define TFSJSON_EXACT_DOUBLE 1
#endif

/* Enough digits for a correct rounding: the middle of 2 consecutive values has at most 768 digits, and some strtod ignore the next ones */
#define TFSJSON_DIGITS              768

/* digits is not empty and does not start with 0 */
static double tfsjson_make_double(char* digits, unsigned count, long exponent) {
#ifndef TFSJSON_NO_LIBC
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

#if TFSJSON_EXACT_DOUBLE
/* Same as 10^n, n is the count of digits after the decimal separator, or the exponent */
static const double tfsjson_powers[] = {
    1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
    1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
};
#ifdef TFSJSON_WORD
static const unsigned tfsjson_powers_integer[] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000 };
#endif

#ifdef TFSJSON_WORD
/* Value of 8 digits, return 0 if there is something else */
static int tfsjson_8_digits(uint64_t x, uint64_t* result) {
    const uint64_t mask = (uint64_t)0xFF << 32 | 0xFF;
    x -= TFSJSON_ALL('0');
    if ((x | (x + TFSJSON_ALL(0x7F - 9))) & TFSJSON_ALL(0x80)) {
        return 0;
    }
    x = x * 10 + (x >> 8); /* Values of 2 digits, 1 byte of 2 */
    *result = ((x & mask) * ((uint64_t)1000000 << 32 | 100) + (x >> 16 & mask) * ((uint64_t)10000 << 32 | 1)) >> 32;
    return 1;
}

/* Same as tfsjson_to_double_fast, without loop: 1 to 7 digits, decimal separator, 1 to 8 digits, at least 8 characters */
static int tfsjson_to_double_short(const char* p, const char* end, double* result) {
    uint64_t x, integer, fraction, found;
    unsigned integer_len, fraction_len;
    const int negative = *p == '-';
    double value;
    p += negative;
    if (end - p < 8) {
        return 0;
    }
    memcpy(&x, p, 8);
    found = TFSJSON_EQUAL(x, '.');
    if (!found) {
        return 0;
    }
    integer_len = tfsjson_first_bit(found) >> 3;
    fraction_len = (unsigned)(end - p) - integer_len - 1;
    if (!integer_len || fraction_len - 1 > 7) {
        return 0;
    }
    /* Other characters are replaced by "0" before the digits */
    x = x << (64 - 8 * integer_len) | TFSJSON_ALL('0') >> 8 * integer_len;
    if (!tfsjson_8_digits(x, &integer)) {
        return 0;
    }
    memcpy(&x, end - 8, 8);
    if (fraction_len < 8) {
        x = (x >> (64 - 8 * fraction_len) << (64 - 8 * fraction_len)) | TFSJSON_ALL('0') >> 8 * fraction_len;
    }
    if (!tfsjson_8_digits(x, &fraction)) {
        return 0;
    }
    value = ((double)(integer * tfsjson_powers_integer[fraction_len] + fraction)) / tfsjson_powers[fraction_len]; /* Less than 10^15 */
    *result = negative ? -value : value;
    return 1;
}
#endif

/* Most of numbers: at most 19 digits and no exponent. Return 0 if it is something else (it may be valid) */
static int tfsjson_to_double_fast(const char* p, const char* end, double* result) {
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
        value /= tfsjson_powers[count];
    }
    *result = negative ? -value : value;
    return 1;
}
#endif

static TFSJSON_GENERIC int tfsjson_to_double_generic(const tfsjson_string* v, double* result) {
#if TFSJSON_EXACT_DOUBLE
    uint64_t mantissa = 0;
#endif
    char small[64];
    const char* end;
    const char* p = tfsjson_number_text(v, small, sizeof(small), &end);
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
#if TFSJSON_EXACT_DOUBLE
    if (p != v->buf && tfsjson_to_double_fast(p, end, result)) {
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
#if TFSJSON_EXACT_DOUBLE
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
#if TFSJSON_EXACT_DOUBLE
    else if (count <= 19 && !(mantissa >> 53) && exponent >= -22 && exponent <= 22) {
        value = (double)mantissa;
        value = exponent < 0 ? value / tfsjson_powers[-exponent] : value * tfsjson_powers[exponent];
    }
#endif
    else if (exponent + (long)count > 400) {
        return -1; /* Too big */
    }
    else if (exponent + (long)count < -400) {
        value = 0;
    }
    else {
        char digits[TFSJSON_DIGITS + 10];
        unsigned i = 0;
        exponent += (long)count;
        for (p = first; p < last; p++) {
            if (*p == '.') {
                continue;
            }
            if (i < TFSJSON_DIGITS) {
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
        value = tfsjson_make_double(digits, i, exponent - (long)i);
        if (value > DBL_MAX) {
            return -1;
        }
    }
    *result = negative ? -value : value;
    return 0;
}

int tfsjson_to_double(const tfsjson_string* v, double* result) {
#if TFSJSON_EXACT_DOUBLE
    if (v->len && !(v->flags & TFSJSON_FLAG_MUST_BE_DECODED)) {
        const char* p = v->buf;
        const char* end = p + v->len;
#ifdef TFSJSON_WORD
        if (tfsjson_to_double_short(p, end, result)) {
            return 0;
        }
#endif
        if (tfsjson_to_double_fast(p, end, result)) {
            return 0;
        }
    }
#endif
    return tfsjson_to_double_generic(v, result);
}

int tfsjson_to_bool(const tfsjson_string* v, int* result) {
    char small[64];
    const char* end;
    const char* p;
    tfsjson_string text;
#ifdef TFSJSON_WORD
    /* Most usual cases: nothing around */
    if (v->len == 4 && !memcmp(v->buf, "true", 4)) {
        *result = 1;
        return 0;
    }
    if (v->len == 5 && !memcmp(v->buf, "fals", 4) && v->buf[4] == 'e') {
        *result = 0;
        return 0;
    }
#endif
    p = tfsjson_number_text(v, small, sizeof(small), &end);
    if (!p) {
        return -1;
    }
    text.buf = p;
    text.len = (unsigned)(end - p);
    text.flags = 0;
    if (tfsjson_equal(text, "true")) {
        *result = 1;
        return 0;
    }
    if (tfsjson_equal(text, "false")) {
        *result = 0;
        return 0;
    }
    return -1;
}

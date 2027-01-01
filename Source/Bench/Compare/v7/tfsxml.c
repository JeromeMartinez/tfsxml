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
#include <stddef.h>
#ifndef TFSXML_NO_LIBC
    #include <stdlib.h>
    #include <string.h>
#endif

/*
 * priv flags:
 * bit 0: inside an element header (attributes not all parsed)
 * bit 1: the last element is not empty, and its content is not yet entered nor skipped
 * bit 2: the rest of the content of the last element must be skipped
 * bit 3: a skip is in progress: what is before priv->buf is skipped, the state is what priv->buf is in
 * bit 4: this skip is the one of tfsxml_leave (else it is the one of the last element)
 * bits 5-7: attribute / value flags for the beginning of the text in progress
 * bits 8-15: state
 *
 * priv depth:
 * bit 0: no more data after the buffer (tfsxml_finish)
 * bits 1-10: count of entered elements
 *
 * priv checked:
 * count of levels of the skip in progress,
 * else, if there is a state, length already checked of the item starting at priv->buf (it is returned to the caller, so nothing is consumed),
 * else length of the last start tag name, only for predicting the length of the next end tag name
 */
#define TFSXML_HEADER   1u
#define TFSXML_OPEN     2u
#define TFSXML_SKIP     4u
#define TFSXML_STARTED  8u
#define TFSXML_LEAVING  16u
#define TFSXML_CONTENT  32u
#define TFSXML_STATE    8

#define TFSXML_FINISHED  1u
#define TFSXML_DEPTH_ONE 2u
#define TFSXML_DEPTH_MAX (1023u * TFSXML_DEPTH_ONE)

/* Place in an item which is not complete, from which its end is searched when more data is available */
enum tfsxml_state {
    tfsxml_state_none,      /* Not in an item: it is complete */
    tfsxml_state_open,      /* Same, after the start tag of an element which is not empty */
    tfsxml_state_text,
    tfsxml_state_cdata,     /* Until "]]>" */
    tfsxml_state_comment,   /* Until "-->" */
    tfsxml_state_pi,        /* Until "?>" */
    tfsxml_state_quote,     /* Until a double quote */
    tfsxml_state_apos,      /* Until a single quote */
    tfsxml_state_markup,    /* Until ">": other markup, end of a start tag after "/" */
    tfsxml_state_doctype,   /* DOCTYPE, before its internal subset */
    tfsxml_state_subset,    /* Internal subset of a DOCTYPE */
    tfsxml_state_name,      /* Element name, or attribute value without quotes */
    tfsxml_state_header,    /* Before an attribute or the end of a start tag */
    tfsxml_state_attr,      /* Attribute name */
    tfsxml_state_space,     /* After an attribute name */
    tfsxml_state_equal      /* After "=" */
};
/* An item in another one, parent is the state after its end */
#define tfsxml_in(state, parent) ((int)(state) | (int)(parent) << 4)

/*
 * name flags:
 * bits 2+: type
 *
 * attribute / value flags:
 * TFSXML_REFERENCE: it has references and no CDATA section
 * TFSXML_ENCODED: it has CDATA sections, and maybe references
 * TFSXML_ENCODED | TFSXML_CDATA: it is a single CDATA section, without anything else
 */
#define TFSXML_REFERENCE 1u
#define TFSXML_CDATA     4u
#define TFSXML_TYPE(type) ((unsigned)(type) << TFSXML_TYPE_OFFSET)

#define tfsxml_is_space(c) ((c) == ' ' || (c) == '\n' || (c) == '\t' || (c) == '\r')

/* Characters ending names are all lower than "?", most of name characters are not */
#define tfsxml_is_name_end(c) ((unsigned char)(c) < '?' && (tfsxml_is_space(c) || (c) == '/' || (c) == '>'))
#define tfsxml_is_attr_name_end(c) ((unsigned char)(c) < '?' && (tfsxml_is_space(c) || (c) == '/' || (c) == '>' || (c) == '='))

/** -------------------------------------------------------------------------
        Scan helpers
------------------------------------------------------------------------- **/

/* LIKELY: usual case. GENERIC: function handling all the cases, called if the short code for the most usual ones is not enough, it must not slow
 * down this short code. COLD: same, and seldom called. KEEP_JUMP: in the code after a condition, the compiler can not replace the jump by a conditional move
 * of x, so what follows does not wait for x if the processor predicts the jump */
#if defined(__GNUC__)
    #define TFSXML_LIKELY(x) __builtin_expect(!!(x), 1)
    #define TFSXML_GENERIC __attribute__((noinline))
    #define TFSXML_COLD __attribute__((noinline, cold))
    #define TFSXML_INLINE __inline__ __attribute__((always_inline))
    #define TFSXML_KEEP_JUMP(x) __asm__("" : "+r"(x))
#elif defined(_MSC_VER)
    #include <intrin.h>
    #define TFSXML_LIKELY(x) (x)
    #define TFSXML_GENERIC __declspec(noinline)
    #define TFSXML_COLD __declspec(noinline)
    #define TFSXML_INLINE __forceinline
    #define TFSXML_KEEP_JUMP(x) _ReadWriteBarrier()
#else
    #define TFSXML_LIKELY(x) (x)
    #define TFSXML_GENERIC
    #define TFSXML_COLD
    #define TFSXML_INLINE
    #define TFSXML_KEEP_JUMP(x) (void)0
#endif

/* Words of 8 bytes: several characters are searched in 8 bytes at once, without branch on each byte
 * Used only if it is fast: 64-bit little endian processors or WebAssembly, and a compiler known for replacing memcpy() by a single load */
#if !defined(TFSXML_NO_WORD) && !defined(TFSXML_NO_LIBC) && ((defined(__GNUC__) && (defined(__LP64__) || defined(__wasm__)) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__) \
    || (defined(__GNUC__) && defined(_WIN64)) || (defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))))
    #define TFSXML_WORD
    #if defined(__GNUC__)
        #define tfsxml_first_bit(mask) ((size_t)(sizeof(mask) == 4 ? (unsigned)__builtin_ctz((unsigned)(mask)) : (unsigned)__builtin_ctzll(mask)))
    #else
        static __forceinline size_t tfsxml_first_bit(tfsxml_uint64 mask) {
            unsigned long i;
            _BitScanForward64(&i, mask);
            return i;
        }
    #endif
    /* The highest bit of a byte is set if the byte is c (or is less than c, c <= 0x80). Bytes after the first one found may be wrong */
    #define TFSXML_ALL(c)      (~(tfsxml_uint64)0 / 0xFF * (unsigned char)(c))
    #define TFSXML_ZERO(x)     (((x) - TFSXML_ALL(1)) & ~(x) & TFSXML_ALL(0x80))
    #define TFSXML_EQUAL(x, c) TFSXML_ZERO((x) ^ TFSXML_ALL(c))
    #define TFSXML_LESS(x, c)  (((x) - TFSXML_ALL(c)) & ~(x) & TFSXML_ALL(0x80))
#endif

/* Blocks: 16 bytes with SSE2 or NEON, available with all the x86-64 or ARM64 processors, or with WebAssembly SIMD, else words of 8 bytes
 * A mask is not 0 if a byte is found, TFSXML_FIRST() is the position of the first one, TFSXML_BEFORE() is the mask of the bytes before it (the mask
 * of another character can not have the bits of the found bytes) */
#if defined(TFSXML_WORD) && defined(__wasm_simd128__)
    #define TFSXML_SIMD128
    #include <wasm_simd128.h>
    typedef v128_t tfsxml_block;
    typedef unsigned tfsxml_mask;
    #define TFSXML_LOAD(x, p)        ((x) = wasm_v128_load(p))
    #define TFSXML_STORE(p, x)       wasm_v128_store(p, x)
    #define TFSXML_SAME(x, c)        wasm_i8x16_eq(x, wasm_i8x16_splat(c))
    #define TFSXML_CONTROL(x)        wasm_i8x16_eq(wasm_u8x16_min(x, wasm_i8x16_splat(' ')), x) /* Or a space */
    #define TFSXML_ALL_16(c)         wasm_i8x16_splat(c)
    #define TFSXML_SAME_16(x, y)     wasm_i8x16_eq(x, y)
    #define TFSXML_OR(x, y)          wasm_v128_or(x, y)
    #define TFSXML_AND(x, y)         wasm_v128_and(x, y)
    #define TFSXML_MASK(x)           ((unsigned)wasm_i8x16_bitmask(x))
    #define TFSXML_FIRST(mask)       tfsxml_first_bit(mask)
    #define TFSXML_BEFORE(mask)      ((mask) - 1)
#elif defined(TFSXML_WORD) && !defined(TFSXML_NO_SSE2) && (defined(__SSE2__) || (defined(_M_X64) && !defined(_M_ARM64EC)))
    #define TFSXML_SSE2
    #include <emmintrin.h>
    typedef __m128i tfsxml_block;
    typedef unsigned tfsxml_mask;
    #define TFSXML_LOAD(x, p)        ((x) = _mm_loadu_si128((const __m128i*)(const void*)(p)))
    #define TFSXML_STORE(p, x)       _mm_storeu_si128((__m128i*)(void*)(p), x)
    #define TFSXML_SAME(x, c)        _mm_cmpeq_epi8(x, _mm_set1_epi8(c))
    #define TFSXML_CONTROL(x)        _mm_cmpeq_epi8(_mm_min_epu8(x, _mm_set1_epi8(' ')), x) /* Or a space */
    #define TFSXML_ALL_16(c)         _mm_set1_epi8(c)
    #define TFSXML_SAME_16(x, y)     _mm_cmpeq_epi8(x, y)
    #define TFSXML_OR(x, y)          _mm_or_si128(x, y)
    #define TFSXML_AND(x, y)         _mm_and_si128(x, y)
    #define TFSXML_MASK(x)           ((unsigned)_mm_movemask_epi8(x))
    #define TFSXML_FIRST(mask)       tfsxml_first_bit(mask)
    #define TFSXML_BEFORE(mask)      ((mask) - 1)
#elif defined(TFSXML_WORD) && !defined(TFSXML_NO_NEON) && ((defined(__aarch64__) && defined(__ARM_NEON)) || (defined(_MSC_VER) && defined(_M_ARM64)))
    #define TFSXML_NEON
    #include <arm_neon.h>
    typedef uint8x16_t tfsxml_block;
    typedef tfsxml_uint64 tfsxml_mask; /* 4 bits per byte */
    #define TFSXML_MASK(x)           vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(x), 4)), 0)
    #define TFSXML_LOAD(x, p)        ((x) = vld1q_u8((const unsigned char*)(p)))
    #define TFSXML_STORE(p, x)       vst1q_u8((unsigned char*)(p), x)
    #define TFSXML_SAME(x, c)        vceqq_u8(x, vdupq_n_u8((unsigned char)(c)))
    #define TFSXML_CONTROL(x)        vcleq_u8(x, vdupq_n_u8(' ')) /* Or a space */
    #define TFSXML_ALL_16(c)         vdupq_n_u8(c)
    #define TFSXML_SAME_16(x, y)     vceqq_u8(x, y)
    #define TFSXML_OR(x, y)          vorrq_u8(x, y)
    #define TFSXML_AND(x, y)         vandq_u8(x, y)
    #define TFSXML_FIRST(mask)       (tfsxml_first_bit(mask) >> 2)
    #define TFSXML_BEFORE(mask)      ((mask) - 1)
#elif defined(TFSXML_WORD)
    typedef tfsxml_uint64 tfsxml_block;
    typedef tfsxml_uint64 tfsxml_mask;
    #define TFSXML_LOAD(x, p)        memcpy(&(x), p, 8)
    #define TFSXML_STORE(p, x)       memcpy(p, &(x), 8)
    #define TFSXML_SAME(x, c)        TFSXML_EQUAL(x, c)
    #define TFSXML_MASK(x)           (x)
    #define TFSXML_FIRST(mask)       (tfsxml_first_bit(mask) >> 3)
    #define TFSXML_BEFORE(mask)      ((mask) ^ ((mask) - 1)) /* Only the first bit is sure */
#endif
#if defined(TFSXML_SSE2) || defined(TFSXML_NEON) || defined(TFSXML_SIMD128)
    #define TFSXML_BLOCK_16
    #define TFSXML_MASK_BITS         (sizeof(tfsxml_mask) == 8 ? 4 : 1) /* Per byte */
    /* 4 blocks, the first one at p and the other ones at the offsets a, b and c */
    #define TFSXML_LOAD_4(x, p, a, b, c)  (TFSXML_LOAD((x)[0], p), TFSXML_LOAD((x)[1], (p) + (a)), TFSXML_LOAD((x)[2], (p) + (b)), TFSXML_LOAD((x)[3], (p) + (c)))
    #define TFSXML_STORE_4(p, x, a, b, c) (TFSXML_STORE(p, (x)[0]), TFSXML_STORE((p) + (a), (x)[1]), TFSXML_STORE((p) + (b), (x)[2]), TFSXML_STORE((p) + (c), (x)[3]))
    #define TFSXML_SAME_4(x, c)      TFSXML_OR(TFSXML_OR(TFSXML_SAME((x)[0], c), TFSXML_SAME((x)[1], c)), TFSXML_OR(TFSXML_SAME((x)[2], c), TFSXML_SAME((x)[3], c)))
#endif
#ifdef TFSXML_WORD
    #define TFSXML_FIND(x, c)        TFSXML_MASK(TFSXML_SAME(x, c))
    #define TFSXML_BLOCK_SIZE        ((int)sizeof(tfsxml_block))
#endif

/* AVX2 (32 bytes) for long contents and for decoding, other short contents are faster with SSE2
 * Used if the processor has it, this is checked at runtime. Else the content is handled only by the SSE2 code, with same results */
#if defined(TFSXML_SSE2) && !defined(TFSXML_NO_AVX2)
    #if defined(__AVX2__)
        #define TFSXML_AVX2
        #define tfsxml_has_avx2() 1
    #elif defined(__GNUC__) && ((defined(__clang__) && __clang_major__ >= 4) || (!defined(__clang__) && __GNUC__ >= 8))
        #define TFSXML_AVX2 __attribute__((target("avx2")))
        #define tfsxml_cpuid(info, leaf) __asm__ __volatile__("cpuid" : "=a"(info[0]), "=b"(info[1]), "=c"(info[2]), "=d"(info[3]) : "a"(leaf), "c"(0))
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
static int tfsxml_avx2_known; /* 0: not yet known, 1: no, 2: yes. Several threads may set it, to the same value */
/* The compilers provide a function for that, but it is bigger than the whole AVX2 code */
static TFSXML_COLD int tfsxml_detect_avx2(void) {
    int result = 1;
    unsigned info[4];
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
    tfsxml_set(tfsxml_avx2_known, result);
    return result;
}
static TFSXML_INLINE int tfsxml_has_avx2(void) {
    const int known = tfsxml_get(tfsxml_avx2_known);
    return (known ? known : tfsxml_detect_avx2()) == 2;
}
#endif
#if defined(TFSXML_BLOCK_16) && !defined(TFSXML_AVX2)
#define TFSXML_BLOCK_64 /* Long contents by 4 blocks of 16 bytes */
#endif
#ifdef TFSXML_AVX2
#include <immintrin.h>
#define TFSXML_LOAD_32(p)    _mm256_loadu_si256((const __m256i*)(const void*)(p))
#define TFSXML_FIND_32(x, c) ((unsigned)_mm256_movemask_epi8(_mm256_cmpeq_epi8(x, c)))
#endif

#ifdef TFSXML_BLOCK_16
/* Bit i is set if byte i of the 4 blocks, or of the 64 bytes at p, is c */
static TFSXML_INLINE tfsxml_uint64 tfsxml_find_in_blocks(const tfsxml_block* x, char c) {
#ifdef TFSXML_NEON
    static const unsigned char bits[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
    const uint8x16_t all = vdupq_n_u8((unsigned char)c), bit = vld1q_u8(bits);
    const uint8x16_t x0 = vandq_u8(vceqq_u8(x[0], all), bit), x1 = vandq_u8(vceqq_u8(x[1], all), bit);
    const uint8x16_t x2 = vandq_u8(vceqq_u8(x[2], all), bit), x3 = vandq_u8(vceqq_u8(x[3], all), bit);
    const uint8x16_t sum = vpaddq_u8(vpaddq_u8(x0, x1), vpaddq_u8(x2, x3));
    return vgetq_lane_u64(vreinterpretq_u64_u8(vpaddq_u8(sum, sum)), 0);
#else
    return TFSXML_FIND(x[0], c) | TFSXML_FIND(x[1], c) << 16 | (tfsxml_uint64)(TFSXML_FIND(x[2], c) | TFSXML_FIND(x[3], c) << 16) << 32;
#endif
}
static tfsxml_uint64 tfsxml_find_in_64(const char* p, char c) {
    tfsxml_block x[4];
    TFSXML_LOAD_4(x, p, 16, 32, 48);
    return tfsxml_find_in_blocks(x, c);
}
#endif

/* First c in [p, end), NULL if not found
 * Searched characters are often near, the first bytes are tested before calling memchr() (faster for long content only) */
static const char* tfsxml_find(const char* p, const char* end, char c) {
    const char* near_end = end;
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
#endif
#ifndef TFSXML_NO_LIBC
    if (end - p > 16) {
        near_end = p + 16;
    }
#endif
    for (; p < near_end; p++) {
        if (*p == c) {
            return p;
        }
    }
#ifndef TFSXML_NO_LIBC
    if (p < end) {
        return (const char*)memchr(p, c, (size_t)(end - p));
    }
#endif
    return NULL;
}

/* First c in [p, end), NULL if not found. TFSXML_REFERENCE is added to flags if there is a "&" before it
 * This version is for short contents and for the last bytes of the other ones */
static TFSXML_GENERIC const char* tfsxml_find_content_near(const char* p, const char* end, char c, tfsxml_uint64* flags) {
    const char* const q = tfsxml_find(p, end, c);
    if (!*flags && tfsxml_find(p, q ? q : end, '&')) {
        *flags = TFSXML_REFERENCE;
    }
    return q;
}

#ifdef TFSXML_AVX2
TFSXML_AVX2 static const char* tfsxml_find_content_avx2(const char* p, const char* end, char c, tfsxml_uint64* flags) {
    const __m256i all = _mm256_set1_epi8(c), all_reference = _mm256_set1_epi8('&');
    __m256i references = _mm256_setzero_si256();
    for (; end - p >= 64; p += 64) {
        const __m256i x = TFSXML_LOAD_32(p), y = TFSXML_LOAD_32(p + 32);
        const __m256i found_x = _mm256_cmpeq_epi8(x, all), found_y = _mm256_cmpeq_epi8(y, all);
        const __m256i reference_x = _mm256_cmpeq_epi8(x, all_reference), reference_y = _mm256_cmpeq_epi8(y, all_reference);
        if (_mm256_movemask_epi8(_mm256_or_si256(found_x, found_y))) {
            const tfsxml_uint64 found = (unsigned)_mm256_movemask_epi8(found_x) | (tfsxml_uint64)_mm256_movemask_epi8(found_y) << 32;
            const tfsxml_uint64 reference = (unsigned)_mm256_movemask_epi8(reference_x) | (tfsxml_uint64)_mm256_movemask_epi8(reference_y) << 32;
#ifdef _MSC_VER
            /* No jump before the last AVX2 instruction, else MSVC does not clean the registers after it, and the next SSE2 instructions are slow */
            *flags |= (unsigned)_mm256_movemask_epi8(references) | (reference & (found - 1)) ? TFSXML_REFERENCE : 0;
#else
            *flags |= _mm256_movemask_epi8(references) || (reference & (found - 1)) ? TFSXML_REFERENCE : 0;
#endif
            return p + tfsxml_first_bit(found);
        }
        references = _mm256_or_si256(references, _mm256_or_si256(reference_x, reference_y));
    }
    *flags |= _mm256_movemask_epi8(references) ? TFSXML_REFERENCE : 0;
    return tfsxml_find_content_near(p, end, c, flags);
}
#endif

static const char* tfsxml_find_content(const char* p, const char* end, char c, tfsxml_uint64* flags) {
#ifdef TFSXML_AVX2
    if (tfsxml_has_avx2()) {
        return tfsxml_find_content_avx2(p, end, c, flags);
    }
#elif defined(TFSXML_BLOCK_64)
    if (end - p >= 64) {
        tfsxml_block references = TFSXML_ALL_16(0);
        do {
            tfsxml_block x[4];
            TFSXML_LOAD_4(x, p, 16, 32, 48);
            if (TFSXML_MASK(TFSXML_SAME_4(x, c))) {
                const tfsxml_uint64 found = tfsxml_find_in_blocks(x, c);
                *flags |= (tfsxml_find_in_blocks(x, '&') & (found - 1)) || TFSXML_MASK(references) ? TFSXML_REFERENCE : 0;
                return p + tfsxml_first_bit(found);
            }
            references = TFSXML_OR(references, TFSXML_SAME_4(x, '&'));
            p += 64;
        } while (end - p >= 64);
        *flags |= TFSXML_MASK(references) ? TFSXML_REFERENCE : 0;
    }
#elif defined(TFSXML_WORD)
    for (; end - p >= TFSXML_BLOCK_SIZE; p += TFSXML_BLOCK_SIZE) {
        tfsxml_block x;
        tfsxml_mask found;
        TFSXML_LOAD(x, p);
        found = TFSXML_FIND(x, c);
        if (TFSXML_FIND(x, '&') & TFSXML_BEFORE(found)) {
            *flags |= TFSXML_REFERENCE;
        }
        if (found) {
            return p + TFSXML_FIRST(found);
        }
    }
#endif
    return tfsxml_find_content_near(p, end, c, flags);
}

/* First ">" preceded by count c ("]]>", "-->" or "?>") in [p, end), NULL if not found */
static const char* tfsxml_find_end(const char* p, const char* end, char c, int count) {
#ifdef TFSXML_BLOCK_16
    while (end - p >= 16 + count) {
        tfsxml_block x, y;
        tfsxml_mask found;
        TFSXML_LOAD(x, p);
        TFSXML_LOAD(y, p + count);
        found = TFSXML_MASK(TFSXML_AND(TFSXML_SAME(x, c), TFSXML_SAME(y, '>')));
        if (!found) {
            p += 16;
            continue;
        }
        p += TFSXML_FIRST(found) + 1;
        if (count == 1 || *p == c) {
            return p + count - 1;
        }
    }
#endif
    for (;;) {
        const char* q = tfsxml_find(p, end, '>');
        if (!q || (q - p >= count && q[-1] == c && (count == 1 || q[-2] == c))) {
            return q;
        }
        p = q + 1;
    }
}

/* Short items: their end is searched in the TFSXML_SHORT bytes at p (they must be available), return 0 if it is not there, else len is its place
 * Words are faster than NEON for that, because it has no instruction for having a mask */
#define TFSXML_SHORT 16u

/* Bytes needed for 3 short items and what is around them: end tag, text and name of the next tag, or name (2 times this size) and value of an attribute */
#define TFSXML_SHORT_ITEMS (3 * TFSXML_SHORT + 3)

/* Place of the first byte which is found, found is not 0 and has this count of bits for each byte
 * The length of a name is usually predicted by the processor, so jumps are used: what follows does not wait for this length. WebAssembly is faster without
 * them */
#ifdef TFSXML_WORD
#if defined(TFSXML_BLOCK_16) && !defined(TFSXML_NEON)
typedef unsigned tfsxml_jump;
#else
typedef tfsxml_uint64 tfsxml_jump;
#endif
#if defined(__aarch64__) && defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 9
    #define TFSXML_OFTEN(x) __builtin_expect_with_probability(!!(x), 1, 0.6) /* Else GCC moves the last jump away, and 2 more jumps are slower */
#else
    #define TFSXML_OFTEN(x) (x)
#endif
static TFSXML_INLINE size_t tfsxml_first_jump(tfsxml_jump found, int bits) {
#ifndef __wasm__
    size_t i = 0;
    #define TFSXML_JUMP(count) \
        if (TFSXML_OFTEN(!(found & (((tfsxml_uint64)1 << (count) * bits) - 1)))) { \
            TFSXML_KEEP_JUMP(i); \
            i += count; \
            found >>= (count) * bits; \
        }
    if (bits == 1) {
        TFSXML_JUMP(8)
    }
    TFSXML_JUMP(4)
    TFSXML_JUMP(2)
    TFSXML_JUMP(1)
    return i;
#else
    return tfsxml_first_bit(found) / (unsigned)bits;
#endif
}
#endif

/* Same as len, but what follows does not wait for it if it is the expected one, because the processor predicts the jump. The expected one is read twice, and
 * the compiler can not know that both are the same. ARM64 processors are faster without it */
static TFSXML_INLINE size_t tfsxml_expect(size_t len, tfsxml_uint64* expected) {
#ifdef TFSXML_SSE2
    const size_t result = (size_t)*(volatile tfsxml_uint64*)expected;
    if (TFSXML_LIKELY(len == *expected)) {
        return result;
    }
    *expected = len; /* So the jump can not be replaced by a conditional move */
#else
    (void)expected;
#endif
    return len;
}

/* Element name, or another control character. expected: length of the last start tag name (for tfsxml_expect), NULL if this name is not the one of an end tag */
static TFSXML_INLINE int tfsxml_short_name(const char* p, size_t* len, tfsxml_uint64* expected) {
#if defined(TFSXML_BLOCK_16) && !defined(TFSXML_NEON)
    tfsxml_block x;
    tfsxml_mask found;
    TFSXML_LOAD(x, p);
    found = TFSXML_MASK(TFSXML_OR(TFSXML_OR(TFSXML_CONTROL(x), TFSXML_SAME(x, '/')), TFSXML_SAME(x, '>')));
    if (!TFSXML_LIKELY(found)) {
        return 0;
    }
    *len = expected ? tfsxml_expect(TFSXML_FIRST(found), expected) : tfsxml_first_jump(found, 1);
    return 1;
#elif defined(TFSXML_WORD)
    size_t i;
    (void)expected;
    for (i = 0; i < TFSXML_SHORT; i += 8) {
        tfsxml_uint64 x;
        memcpy(&x, p + i, 8);
        x = TFSXML_LESS(x, ' ' + 1) | TFSXML_EQUAL(x, '/') | TFSXML_EQUAL(x, '>');
        if (TFSXML_LIKELY(x)) {
            *len = i + tfsxml_first_jump(x, 8);
            return 1;
        }
    }
    return 0;
#else
    size_t i = 0;
    (void)expected;
    while (i < TFSXML_SHORT && !tfsxml_is_name_end(p[i])) {
        i++;
    }
    *len = i;
    return i < TFSXML_SHORT;
#endif
}

/* End of the attribute name at p, NULL if it is not in the first 2 * TFSXML_SHORT bytes */
static TFSXML_INLINE const char* tfsxml_short_attr(const char* p) {
#if defined(TFSXML_BLOCK_16) && !defined(TFSXML_NEON)
    tfsxml_block x;
    tfsxml_mask found;
    if ((unsigned char)*p > '?') { /* Names of 1 or 2 characters are faster without block */
        if (p[1] == '=') {
            return p + 1;
        }
        if (p[2] == '=' && (unsigned char)p[1] > '?') {
            return p + 2;
        }
    }
    #define TFSXML_ATTR_END(x) TFSXML_MASK(TFSXML_OR(TFSXML_OR(TFSXML_CONTROL(x), TFSXML_SAME(x, '=')), TFSXML_OR(TFSXML_SAME(x, '/'), TFSXML_SAME(x, '>'))))
    TFSXML_LOAD(x, p);
    found = TFSXML_ATTR_END(x);
    if (!TFSXML_LIKELY(found)) {
        p += TFSXML_SHORT;
        TFSXML_LOAD(x, p);
        found = TFSXML_ATTR_END(x);
        if (!found) {
            return NULL;
        }
    }
    return p + tfsxml_first_jump(found, 1);
#else
    size_t i;
    for (i = 0; i < 2 * TFSXML_SHORT; i += 4) { /* 4 by 4: less jumps */
        if (!TFSXML_LIKELY(!tfsxml_is_attr_name_end(p[i]))) {
            return p + i;
        }
        if (!TFSXML_LIKELY(!tfsxml_is_attr_name_end(p[i + 1]))) {
            return p + i + 1;
        }
        if (!TFSXML_LIKELY(!tfsxml_is_attr_name_end(p[i + 2]))) {
            return p + i + 2;
        }
        if (!TFSXML_LIKELY(!tfsxml_is_attr_name_end(p[i + 3]))) {
            return p + i + 3;
        }
    }
    return NULL;
#endif
}

/* Text until c, flags is set to TFSXML_REFERENCE if there is a "&" in it, else to 0 */
static TFSXML_INLINE int tfsxml_short_text(const char* p, char c, size_t* len, unsigned* flags) {
#if defined(TFSXML_BLOCK_16) && !defined(TFSXML_NEON)
    tfsxml_block x;
    tfsxml_mask found;
    TFSXML_LOAD(x, p);
    found = TFSXML_FIND(x, c);
    if (!found) {
        return 0;
    }
    *len = TFSXML_FIRST(found);
    *flags = TFSXML_FIND(x, '&') & TFSXML_BEFORE(found) ? TFSXML_REFERENCE : 0;
    return 1;
#elif defined(TFSXML_WORD)
    size_t i;
    *flags = 0;
    for (i = 0; i < TFSXML_SHORT; i += 8) {
        tfsxml_uint64 x, found;
        memcpy(&x, p + i, 8);
        found = TFSXML_EQUAL(x, c);
        if (TFSXML_EQUAL(x, '&') & (found ^ (found - 1))) {
            *flags = TFSXML_REFERENCE;
        }
        if (TFSXML_LIKELY(found)) {
            *len = i + (tfsxml_first_bit(found) >> 3);
            return 1;
        }
    }
    return 0;
#else
    size_t i = 0;
    *flags = 0;
    for (; i < TFSXML_SHORT && p[i] != c; i++) {
        if (p[i] == '&') {
            *flags = TFSXML_REFERENCE;
        }
    }
    *len = i;
    return i < TFSXML_SHORT;
#endif
}

static TFSXML_GENERIC const char* tfsxml_skip_spaces(const char* p, const char* end) {
    while (p < end && tfsxml_is_space(*p)) {
        p++;
    }
    return p;
}

/* End of an element name, end if not found */
static const char* tfsxml_find_name_end(const char* p, const char* end) {
    while (end - p >= (int)TFSXML_SHORT) {
        size_t len;
        if (!tfsxml_short_name(p, &len, NULL)) {
            p += TFSXML_SHORT;
            continue;
        }
        p += len;
        if (tfsxml_is_name_end(*p)) {
            return p;
        }
        p++; /* Other control character */
    }
    while (p < end && !tfsxml_is_name_end(*p)) {
        p++;
    }
    return p;
}

/* Start of markup, p is at "<" and is moved after the start of the markup
 * return the state there. If there is not enough data for knowing it, p is not moved and tfsxml_state_none is returned, or tfsxml_state_open if it is
 * at least known that it is not a CDATA section */
static int tfsxml_markup_start(const char** pp, const char* end) {
    static const char* const starts[] = { "--", "[CDATA[", "DOCTYPE", "" };
    static const unsigned char states[] = { tfsxml_state_comment, tfsxml_state_cdata, tfsxml_state_doctype, tfsxml_state_markup };
    const char* p = *pp + 1;
    const char* q;
    int i;
    if (p == end) {
        return tfsxml_state_none;
    }
    if (*p != '!') {
        const int state = *p == '/' ? tfsxml_state_markup : *p == '?' ? tfsxml_state_pi : tfsxml_state_name;
        *pp = p + (state != tfsxml_state_name);
        return state;
    }
    for (i = 0; ; i++) {
        const char* start = starts[i];
        for (q = p + 1; q < end && *start && *q == *start; q++) {
            start++;
        }
        if (!*start) {
            *pp = q;
            return states[i];
        }
        if (q == end) {
            return i < 2 ? tfsxml_state_none : tfsxml_state_open;
        }
    }
}

/* Go to the end of the item in which p is
 * return tfsxml_state_none or tfsxml_state_open (or the parent if it is tfsxml_state_text) if it is found, p is then after it,
 * else the state for continuing from the new p when more data is available */
static int tfsxml_scan(const char** pp, const char* end, int state) {
    const char* p = *pp;
    while (state > tfsxml_state_text && p < end) {
        switch (state & 15) {
            case tfsxml_state_doctype:
                while (p < end && *p != '>' && *p != '[' && *p != '"' && *p != '\'') {
                    p++;
                }
                if (p < end) {
                    state = *p == '>' ? (int)tfsxml_state_none : *p == '[' ? (int)tfsxml_state_subset : tfsxml_in(*p == '"' ? tfsxml_state_quote : tfsxml_state_apos, tfsxml_state_doctype);
                    p++;
                }
                break;
            case tfsxml_state_subset:
                while (p < end && *p != ']' && *p != '<' && *p != '"' && *p != '\'') {
                    p++;
                }
                if (p < end && *p == '<') {
                    const int start = tfsxml_markup_start(&p, end);
                    if (start <= tfsxml_state_open) {
                        *pp = p;
                        return state;
                    }
                    if (start == tfsxml_state_comment || start == tfsxml_state_pi) {
                        state = tfsxml_in(start, tfsxml_state_subset);
                    }
                }
                else if (p < end) {
                    state = *p == ']' ? (int)tfsxml_state_markup : tfsxml_in(*p == '"' ? tfsxml_state_quote : tfsxml_state_apos, tfsxml_state_subset);
                    p++;
                }
                break;
            case tfsxml_state_name:
                p = tfsxml_find_name_end(p, end);
                if (p < end) {
                    state >>= 4;
                }
                break;
            case tfsxml_state_header:
                p = tfsxml_skip_spaces(p, end);
                if (p == end) {
                    break;
                }
                if (*p == '>' || *p == '/') {
                    state = *p == '>' ? tfsxml_state_open : tfsxml_state_markup;
                    p++;
                    break;
                }
                state = tfsxml_in(tfsxml_state_attr, tfsxml_state_header);
                /* Fall through */
            case tfsxml_state_attr:
                while (p < end && !tfsxml_is_attr_name_end(*p)) {
                    p++;
                }
                if (p == end) {
                    break;
                }
                state += tfsxml_state_space - tfsxml_state_attr;
                /* Fall through */
            case tfsxml_state_space:
                p = tfsxml_skip_spaces(p, end);
                if (p == end) {
                    break;
                }
                if (*p != '=') {
                    state >>= 4; /* No value */
                    break;
                }
                p++;
                state += tfsxml_state_equal - tfsxml_state_space;
                /* Fall through */
            case tfsxml_state_equal:
                p = tfsxml_skip_spaces(p, end);
                if (p == end) {
                    break;
                }
                state -= tfsxml_state_equal;
                if (*p == '"' || *p == '\'') {
                    state += *p == '"' ? tfsxml_state_quote : tfsxml_state_apos;
                    p++;
                }
                else {
                    state += tfsxml_state_name;
                }
                break;
            default: {
                static const char last[] = "]-?\"'>";
                const int i = (state & 15) - tfsxml_state_cdata;
                const int count = i < 2 ? 2 : i == 2;
                const char* q = count ? tfsxml_find_end(p, end, last[i], count) : tfsxml_find(p, end, last[i]);
                if (!q) {
                    *pp = end - p > count ? end - count : p; /* The last bytes may be the start of the end */
                    return state;
                }
                p = q + 1;
                state >>= 4;
            }
        }
    }
    *pp = p;
    return state;
}

/** -------------------------------------------------------------------------
        Parser helpers
------------------------------------------------------------------------- **/

/* End of the available content. Lengths are 64-bit integers also in a 32-bit program, there the ones of what is in memory are converted to size_t:
 * it is needed for pointers, and faster */
static const char* tfsxml_end(const tfsxml_parser* priv) {
    return priv->buf + (size_t)priv->len;
}

static void tfsxml_move(tfsxml_parser* priv, const char* p) {
    priv->len = (size_t)priv->len - (size_t)(p - priv->buf);
    priv->buf = p;
}

/* The item at priv->buf is not complete: the same function will continue from p with this state */
static TFSXML_COLD int tfsxml_suspend(tfsxml_parser* priv, int state, const char* p, unsigned flags) {
    priv->checked = (size_t)(p - priv->buf);
    priv->flags = (priv->flags & (TFSXML_HEADER | TFSXML_OPEN)) | flags | (unsigned)state << TFSXML_STATE;
    return 1;
}

/* State for resuming, tfsxml_state_none if there is none */
static int tfsxml_resumed(const tfsxml_parser* priv) {
    return (priv->flags & TFSXML_STARTED) || (size_t)priv->checked <= (size_t)priv->len ? (int)(priv->flags >> TFSXML_STATE) : (int)tfsxml_state_none;
}

/* One entered element less, no change if there is no entered element (junk end tag) */
static void tfsxml_depth_decrease(tfsxml_parser* priv) {
    if (priv->depth >= TFSXML_DEPTH_ONE) {
        priv->depth -= TFSXML_DEPTH_ONE;
    }
}

/* Go to the end of the header of the current element, return 1 if more data is needed */
static TFSXML_GENERIC int tfsxml_skip_header(tfsxml_parser* priv) {
    const char* p = priv->buf;
    int state = tfsxml_state_header;
    if (priv->flags & TFSXML_STARTED) {
        state = tfsxml_resumed(priv);
    }
    state = tfsxml_scan(&p, tfsxml_end(priv), state);
    tfsxml_move(priv, p);
    if (state > tfsxml_state_open) {
        priv->flags = TFSXML_HEADER | TFSXML_STARTED | (unsigned)state << TFSXML_STATE;
        return 1;
    }
    priv->flags = state ? TFSXML_OPEN : 0;
    return 0;
}

/* Same, usual attributes are skipped by the fast code */
static TFSXML_GENERIC int tfsxml_leave_header(tfsxml_parser* priv) {
    int result = priv->flags & TFSXML_STARTED;
    while (!result) {
        tfsxml_string n, v;
        result = tfsxml_attr(priv, &n, &v);
    }
    return result < 0 ? 0 : tfsxml_skip_header(priv);
}

#ifdef TFSXML_BLOCK_16
/* Skip of the content by 64 bytes, without test of each character, only for the most usual markups: end tag, and start tag with attributes having
 * a value between double quotes just after the equal sign. Stops before other markups, to be handled by the caller, or at the end of the last level
 * FIND(c) is the place of c in the 64 bytes at p, bit i is for byte i */
#define TFSXML_SKIP_BLOCKS(FIND) \
    while (end - p >= 64) { \
        tfsxml_uint64 lower = FIND('<'); \
        const tfsxml_uint64 greater = FIND('>'), slash = FIND('/'), equal = FIND('='); \
        size_t done = 64; \
        while (lower) { \
            const size_t begin = tfsxml_first_bit(lower); \
            const tfsxml_uint64 after = ~(tfsxml_uint64)1 << (begin & 63); \
            tfsxml_uint64 last = greater & after, tag; \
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
            lower &= ~(tfsxml_uint64)0 << done; \
            done = 64; \
        } \
        if (!done) { \
            break; \
        } \
        p += done; \
    } \
    return p;

/* Place of the end of a start tag having attributes, 0 if it is not in the 64 bytes or if it is not an usual tag */
static TFSXML_INLINE tfsxml_uint64 tfsxml_attributes_end(tfsxml_uint64 quote, tfsxml_uint64 space, tfsxml_uint64 greater, tfsxml_uint64 slash, tfsxml_uint64 equal, size_t begin) {
    const tfsxml_uint64 after = ~(tfsxml_uint64)1 << begin;
    tfsxml_uint64 outside, last, tag;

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


static const char* tfsxml_skip_blocks(const char* p, const char* end, size_t* level) {
    #define TFSXML_FIND_64(c) tfsxml_find_in_64(p, c)
    TFSXML_SKIP_BLOCKS(TFSXML_FIND_64)
    #undef TFSXML_FIND_64
}

#ifdef TFSXML_AVX2
TFSXML_AVX2 static const char* tfsxml_skip_avx2(const char* p, const char* end, size_t* level) {
    #define TFSXML_FIND_64(c) ((tfsxml_uint64)TFSXML_FIND_32(TFSXML_LOAD_32(p + 32), _mm256_set1_epi8(c)) << 32 | TFSXML_FIND_32(TFSXML_LOAD_32(p), _mm256_set1_epi8(c)))
    TFSXML_SKIP_BLOCKS(TFSXML_FIND_64)
    #undef TFSXML_FIND_64
}
#endif
#endif

/* Skip content until the end of count levels of elements (if a skip is in progress, this count is the one of priv with maybe one more)
 * return 0 when done, 1 if more data is needed */
static int tfsxml_skip(tfsxml_parser* priv, tfsxml_uint64 count) {
    const char* p = priv->buf;
    const char* end = tfsxml_end(priv);
    /* Native integer, for the speed of a 32-bit program. If there are more levels, a buffer can not have enough tags for reaching 0 or the biggest integer */
    const size_t max = ~(~(size_t)0 >> 1);
    size_t level = count < max ? (size_t)count : max;
    const tfsxml_uint64 others = count - level;
    int state = (priv->flags & TFSXML_STARTED) ? tfsxml_resumed(priv) : (int)tfsxml_state_none;
#ifdef TFSXML_BLOCK_16
    unsigned wait = 0;
#endif
    for (;;) {
        if (!state) {
            const char* q;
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
                    break;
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
            if (end - p > 1 && p[1] != '!' && p[1] != '?') { /* Tag, the most usual ones do not need the generic code */
                const int is_end = p[1] == '/';
                p = is_end ? tfsxml_find(p + 2, end, '>') : tfsxml_find_name_end(p + 1, end);
                if (p && p < end && *p == '>') {
                    p++;
                    level += is_end ? ~(size_t)0 : 1;
                    if (!level) {
                        break;
                    }
                    continue;
                }
                if (!is_end && p < end) { /* Long tag (the blocks handle the others): the code for reading the attributes is faster than the generic one */
                    tfsxml_parser tag;
                    tfsxml_string n, v;
                    int result;
                    tag.buf = p;
                    tag.len = (size_t)(end - p);
                    tag.flags = TFSXML_HEADER | TFSXML_OPEN;
                    tag.depth = 0;
                    tag.checked = 0;
                    do {
                        result = tfsxml_attr(&tag, &n, &v);
                    } while (!result);
                    if (result < 0) {
                        p = tag.buf;
                        level += tag.flags ? 1 : 0;
                        continue;
                    }
                }
                p = q;
            }
            state = tfsxml_markup_start(&p, end);
            if (state <= tfsxml_state_open) {
                state = tfsxml_state_none;
                break;
            }
            if (state == tfsxml_state_name) {
                state = tfsxml_in(tfsxml_state_name, tfsxml_state_header);
            }
            else if (q[1] == '/') {
                level--;
            }
        }
        state = tfsxml_scan(&p, end, state);
        if (state == tfsxml_state_open) {
            level++;
            state = tfsxml_state_none;
        }
        if (state || !level) {
            break;
        }
    }
    tfsxml_move(priv, p);
    if (!level && !state) {
        priv->flags = 0;
        return 0;
    }
    priv->flags = (priv->flags & TFSXML_LEAVING) | TFSXML_STARTED | (unsigned)state << TFSXML_STATE;
    priv->checked = others + level;
    return 1;
}

/* Count of levels to skip before the next item */
static tfsxml_uint64 tfsxml_level(const tfsxml_parser* priv) {
    return (priv->flags & TFSXML_STARTED) ? priv->checked : (priv->flags & (TFSXML_OPEN | TFSXML_SKIP)) != 0;
}

/* Skip what remains of the previous element (header, content not entered), return 1 if more data is needed */
static int tfsxml_skip_previous(tfsxml_parser* priv) {
    if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
        return 1;
    }
    return (priv->flags & (TFSXML_OPEN | TFSXML_SKIP | TFSXML_STARTED)) ? tfsxml_skip(priv, tfsxml_level(priv)) : 0;
}

/* Text (CDATA sections included) at priv->buf up to other markup, for tfsxml_value if the last element is open, else for tfsxml_text */
static int tfsxml_content(tfsxml_parser* priv, tfsxml_string* v) {
    const unsigned is_value = priv->flags & TFSXML_OPEN;
    const char* p = priv->buf;
    const char* const end = tfsxml_end(priv);
    int state = tfsxml_resumed(priv);
    v->flags = 0;
    if (state == tfsxml_state_text || state == tfsxml_in(tfsxml_state_cdata, tfsxml_state_text)) {
        p += (size_t)priv->checked;
        v->flags = priv->flags / TFSXML_CONTENT & (TFSXML_ENCODED | TFSXML_CDATA);
    }
    else {
        state = tfsxml_state_text;
    }
    for (;;) {
        const char* q;
        int next;
        if (state != tfsxml_state_text) {
            state = tfsxml_scan(&p, end, state);
            if (state != tfsxml_state_text) {
                return tfsxml_suspend(priv, state, p, v->flags * TFSXML_CONTENT);
            }
        }
        q = p < end ? p : NULL;
        if (q && *q != '<') {
            v->flags &= TFSXML_ENCODED; /* There is something else than the CDATA section */
            q = tfsxml_find_content(p, end, '<', &v->flags);
        }
        if (!q) {
            if (priv->depth == TFSXML_FINISHED && !is_value) {
                p = end; /* No more data and no entered element: the text is until the end of the content */
                break;
            }
            return tfsxml_suspend(priv, state, end, v->flags * TFSXML_CONTENT);
        }
        p = q;
        next = tfsxml_markup_start(&p, end);
        if (next == tfsxml_state_none) {
            return tfsxml_suspend(priv, state, p, v->flags * TFSXML_CONTENT);
        }
        if (next != tfsxml_state_cdata) {
            p = q;
            break;
        }
        state = tfsxml_in(tfsxml_state_cdata, tfsxml_state_text);
        v->flags = q == priv->buf ? TFSXML_ENCODED | TFSXML_CDATA : TFSXML_ENCODED;
    }
    priv->flags = is_value ? TFSXML_SKIP : 0; /* The rest of the element content is skipped by the next call, so the value is available without waiting for the end of the element */
    if (p == priv->buf && !is_value) {
        return -1;
    }
    *(const char* volatile*)&v->buf = priv->buf;
    v->len = (size_t)(p - priv->buf);
    tfsxml_move(priv, p);
    return 0;
}

/** -------------------------------------------------------------------------
        Splitting of the XML content in blocks
------------------------------------------------------------------------- **/

int tfsxml_init(tfsxml_parser* priv, const void* buf, tfsxml_uint64 len, unsigned version) {
    static const char bom[] = "\xEF\xBB\xBF";
    unsigned i;

    if (version != 0 || len != (size_t)len) { /* There is no buffer with such length in a 32-bit program */
        return -1;
    }

    priv->buf = (const char*)buf;
    priv->len = len;
    priv->flags = 0;
    priv->depth = 0;
    priv->checked = 0;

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
    tfsxml_move(priv, tfsxml_skip_spaces(priv->buf, tfsxml_end(priv)));
    if (!priv->len) {
        return 1;
    }
    return *priv->buf == '<' ? 0 : -1;
}

int tfsxml_feed(tfsxml_parser* priv, const void* buf, tfsxml_uint64 len) {
    if (len < priv->len || len != (size_t)len) {
        return -1; /* The part not yet consumed is missing, or there is no buffer with such length */
    }
    priv->buf = (const char*)buf;
    priv->len = len;
    priv->depth &= ~TFSXML_FINISHED;
    return 0;
}

int tfsxml_finish(tfsxml_parser* priv) {
    const char* p = priv->buf;
    const char* end = tfsxml_end(priv);
    priv->depth |= TFSXML_FINISHED;
    if (priv->depth != TFSXML_FINISHED || (priv->flags & (TFSXML_HEADER | TFSXML_OPEN | TFSXML_SKIP | TFSXML_STARTED))) {
        return 1; /* An element is not finished */
    }
    p = tfsxml_skip_spaces(p, end);
    return p < end ? 1 : 0;
}

static TFSXML_GENERIC int tfsxml_next_generic(tfsxml_parser* priv, tfsxml_string* n) {
    const char* p;
    const char* end;
    int resumed;

    if (priv->flags & (TFSXML_HEADER | TFSXML_OPEN | TFSXML_SKIP | TFSXML_STARTED)) {
        return tfsxml_skip_previous(priv) ? 1 : tfsxml_next(priv, n);
    }

    p = priv->buf;
    end = tfsxml_end(priv);
    resumed = tfsxml_resumed(priv);
    if ((resumed & 15) == tfsxml_state_text || resumed >> 4 == tfsxml_state_text) {
        resumed = tfsxml_state_none;
    }
    priv->flags = 0;
    for (;;) {
        const char* begin = tfsxml_find(p, end, '<');
        int state, type;
        if (!begin) {
            p = end;
            break;
        }
        p = begin;
        type = tfsxml_markup_start(&p, end);
        if (type <= tfsxml_state_open) {
            break;
        }
        state = type;
        if (resumed) {
            state = resumed;
            p = begin + (size_t)priv->checked;
            resumed = tfsxml_state_none;
        }
        state = tfsxml_scan(&p, end, state);
        if (state) {
            tfsxml_move(priv, begin);
            return tfsxml_suspend(priv, state, p, 0);
        }
        if (type == tfsxml_state_cdata) {
            continue; /* Ignored */
        }
        tfsxml_move(priv, p);
        *(const char* volatile*)&n->buf = begin + 1;
        n->len = (size_t)(p - n->buf) - (type == tfsxml_state_name ? 0 : 1); /* Without ">" */
        n->flags = TFSXML_TYPE(type == tfsxml_state_pi ? TFSXML_INSTRUCTION : type == tfsxml_state_comment ? TFSXML_COMMENT : TFSXML_DECLARATION);
        if (type == tfsxml_state_name) {
            n->flags = TFSXML_TYPE(TFSXML_ELEMENT);
            priv->flags = TFSXML_HEADER | TFSXML_OPEN;
        }
        else if (*n->buf == '/') {
            n->buf++;
            n->len = (size_t)(tfsxml_find_name_end(n->buf, p - 1) - n->buf);
            n->flags = TFSXML_TYPE(TFSXML_ELEMENT);
            tfsxml_depth_decrease(priv);
            return -1;
        }
        return 0;
    }
    tfsxml_move(priv, p);
    if (priv->depth == TFSXML_FINISHED && !priv->len) {
        *(const char* volatile*)&n->buf = NULL;
        n->len = 0;
        n->flags = 0;
        return -1; /* End of the content */
    }
    return 1;
}

/* Name at p which is not short, or not followed by enough bytes, in a start tag or an end tag. All of it may not be available, its end is searched from q */
static TFSXML_GENERIC int tfsxml_next_long(tfsxml_parser* priv, tfsxml_string* n, const char* p, const char* q) {
    const char* const end = tfsxml_end(priv);
    const int is_end = p[-1] == '/';
    q = tfsxml_find_name_end(q, end);
    if (q == end || (is_end && *q != '>')) {
        return tfsxml_next_generic(priv, n);
    }
    *(const char* volatile*)&n->buf = p;
    n->len = (size_t)(q - p);
    n->flags = TFSXML_TYPE(TFSXML_ELEMENT);
    tfsxml_move(priv, q + is_end);
    priv->flags = is_end ? 0 : TFSXML_HEADER | TFSXML_OPEN;
    if (is_end) {
        tfsxml_depth_decrease(priv);
    }
    return -is_end;
}

/* Most usual cases of tfsxml_next, with the last bytes of the content or of the available part */
static TFSXML_GENERIC int tfsxml_next_last(tfsxml_parser* priv, tfsxml_string* n) {
    const char* p = priv->buf;
    const char* const end = tfsxml_end(priv);
    if (priv->flags == TFSXML_SKIP && p[1] == '/') { /* The value is followed by at least 2 bytes, the first one is "<" */
        p = tfsxml_find(p + 2, end, '>');
        p = p ? p + 1 : end;
    }
    else if (priv->flags) {
        return tfsxml_next_generic(priv, n);
    }
    p = tfsxml_skip_spaces(p, end);
    if (end - p > 2 && *p == '<' && (p[1] == '/' || (unsigned char)p[1] > '?')) {
        p += 1 + (p[1] == '/');
        return tfsxml_next_long(priv, n, p, p);
    }
    return tfsxml_next_generic(priv, n);
}

int tfsxml_next(tfsxml_parser* priv, tfsxml_string* n) {
    /* Most usual case: short name of an element or end tag, preceded by a short text or by the end tag of an element with its value read */
    const char* p = priv->buf;
    if (TFSXML_LIKELY(priv->len >= TFSXML_SHORT + 2 && !(priv->flags & ~TFSXML_SKIP))) {
        size_t len;
        unsigned flags;
        if (priv->flags || *p != '<') {
            if (priv->len < TFSXML_SHORT_ITEMS) {
                return tfsxml_next_last(priv, n);
            }
            if (priv->flags) {
                if (p[1] != '/') { /* p is at "<" */
                    return tfsxml_next_generic(priv, n);
                }
                p += 2;
                while (!TFSXML_LIKELY(tfsxml_short_text(p, '>', &len, &flags))) {
                    p += TFSXML_SHORT;
                    if (tfsxml_end(priv) - p < (int)TFSXML_SHORT_ITEMS) {
                        return tfsxml_next_generic(priv, n);
                    }
                }
                p += 1 + tfsxml_expect(len, &priv->checked);
            }
            if (*p != '<') {
                while (!TFSXML_LIKELY(tfsxml_short_text(p, '<', &len, &flags))) {
                    p += TFSXML_SHORT;
                    if (tfsxml_end(priv) - p < (int)TFSXML_SHORT_ITEMS) {
                        return tfsxml_next_generic(priv, n);
                    }
                }
                p += len;
            }
        }
        p++;
        if ((unsigned char)*p > '?') { /* Usual first character of a name */
            if (!TFSXML_LIKELY(tfsxml_short_name(p, &len, NULL))) {
                return tfsxml_next_long(priv, n, p, p + TFSXML_SHORT);
            }
            if (TFSXML_LIKELY(p[len] == '>' || tfsxml_is_name_end(p[len]))) {
                *(const char* volatile*)&n->buf = p;
                n->len = len;
#ifdef TFSXML_SSE2
                priv->checked = len;
#endif
                n->flags = TFSXML_TYPE(TFSXML_ELEMENT);
                tfsxml_move(priv, p + len);
                priv->flags = TFSXML_HEADER | TFSXML_OPEN;
                return 0;
            }
        }
        else if (*p == '/') {
            p++;
            if (!TFSXML_LIKELY(tfsxml_short_name(p, &len, &priv->checked))) {
                return tfsxml_next_long(priv, n, p, p + TFSXML_SHORT);
            }
            if (TFSXML_LIKELY(p[len] == '>')) {
                *(const char* volatile*)&n->buf = p;
                n->len = len;
                n->flags = TFSXML_TYPE(TFSXML_ELEMENT);
                tfsxml_move(priv, p + len + 1);
                priv->flags = 0;
                tfsxml_depth_decrease(priv);
                return -1;
            }
        }
        return tfsxml_next_generic(priv, n);
    }
    return tfsxml_next_last(priv, n);
}

static TFSXML_GENERIC int tfsxml_text_generic(tfsxml_parser* priv, tfsxml_string* v) {
    return tfsxml_skip_previous(priv) ? 1 : tfsxml_content(priv, v);
}

/* Text which is not short, for tfsxml_text or tfsxml_value (the header is already finished) */
static TFSXML_GENERIC int tfsxml_text_long(tfsxml_parser* priv, tfsxml_string* v) {
    const char* const p = priv->buf;
    const char* q;
    v->flags = 0;
    q = tfsxml_find_content(p, tfsxml_end(priv) - 1, '<', &v->flags);
    if (q && q[1] != '!') {
        *(const char* volatile*)&v->buf = p;
        v->len = (size_t)(q - p);
        tfsxml_move(priv, q);
        priv->flags = (priv->flags & TFSXML_OPEN) ? TFSXML_SKIP : 0;
        return 0;
    }
    return tfsxml_content(priv, v);
}

int tfsxml_text(tfsxml_parser* priv, tfsxml_string* v) {
    /* Most usual case: short text followed by a tag */
    if (TFSXML_LIKELY(!priv->flags && priv->len > TFSXML_SHORT)) {
        const char* const p = priv->buf;
        size_t len;
        unsigned flags;
        if (*p == '<' && p[1] != '!') {
            return -1;
        }
        if (!tfsxml_short_text(p, '<', &len, &flags)) {
            return tfsxml_text_long(priv, v);
        }
        if (TFSXML_LIKELY(p[len + 1] != '!')) {
            *(const char* volatile*)&v->buf = p;
            v->len = len;
            v->flags = flags;
            tfsxml_move(priv, p + len);
            return 0;
        }
    }
    return tfsxml_text_generic(priv, v);
}

static TFSXML_GENERIC int tfsxml_attr_generic(tfsxml_parser* priv, tfsxml_string* n, tfsxml_string* v) {
    const char* p = priv->buf;
    const char* const end = tfsxml_end(priv);
    int state;

    if (!(priv->flags & TFSXML_HEADER)) {
        return -1;
    }
    if (priv->flags & TFSXML_STARTED) {
        return tfsxml_skip_header(priv) ? 1 : -1; /* The skip of the attributes is already started */
    }
    state = tfsxml_resumed(priv);
    if (state) {
        p += (size_t)priv->checked;
    }
    else {
        p = tfsxml_skip_spaces(p, end);
        if (p == end) {
            tfsxml_move(priv, p);
            return 1;
        }
        if (p > priv->buf + 1) {
            tfsxml_move(priv, p);
            return tfsxml_attr(priv, n, v); /* Maybe the usual case now */
        }
        tfsxml_move(priv, p);
        if (*p == '>') {
            tfsxml_move(priv, p + 1);
            priv->flags = TFSXML_OPEN;
            return -1;
        }
        if (*p == '/') {
            return tfsxml_skip_header(priv) ? 1 : -1;
        }
        state = tfsxml_state_attr;
    }
    state = tfsxml_scan(&p, end, state);
    if (state) {
        return tfsxml_suspend(priv, state, p, 0);
    }

    /* The attribute is complete, p is after it */
    *(const char* volatile*)&n->buf = priv->buf;
    tfsxml_move(priv, p);
    priv->flags = TFSXML_HEADER | TFSXML_OPEN;
    *(const char* volatile*)&v->buf = n->buf;
    v->len = 0;
    v->flags = 0;
    while (!tfsxml_is_attr_name_end(*v->buf)) {
        v->buf++;
    }
    n->len = (size_t)(v->buf - n->buf);
    n->flags = 0;
    *(const char* volatile*)&v->buf = tfsxml_skip_spaces(v->buf, p);
    if (*v->buf == '=') {
        *(const char* volatile*)&v->buf = tfsxml_skip_spaces(v->buf + 1, p);
        if (*v->buf == '"' || *v->buf == '\'') {
            v->buf++;
            p--;
        }
        v->len = (size_t)(p - v->buf);
        if (tfsxml_find(v->buf, p, '&')) {
            v->flags = TFSXML_REFERENCE;
        }
    }
    return 0;
}

/* Value longer than TFSXML_SHORT, v->buf is its start and all of it may not be available */
static TFSXML_GENERIC int tfsxml_attr_long(tfsxml_parser* priv, tfsxml_string* n, tfsxml_string* v) {
    const char quote = v->buf[-1];
    const char* p;
    v->flags = 0;
    p = quote == '"' || quote == '\'' ? tfsxml_find_content(v->buf, tfsxml_end(priv), quote, &v->flags) : NULL;
    if (!p) {
        return tfsxml_attr_generic(priv, n, v);
    }
    v->len = (size_t)(p - v->buf);
    tfsxml_move(priv, p + 1);
    return 0;
}

int tfsxml_attr(tfsxml_parser* priv, tfsxml_string* n, tfsxml_string* v) {
    /* Most usual cases: short name after 1 space, no space around "=", quoted value, or end of the header */
    if (TFSXML_LIKELY(priv->flags == (TFSXML_HEADER | TFSXML_OPEN) && priv->len >= TFSXML_SHORT_ITEMS)) {
        const char* p = priv->buf;
        if (TFSXML_LIKELY(*p == '>')) { /* Else it is put away, as it returns an error */
            tfsxml_move(priv, p + 1);
            priv->flags = TFSXML_OPEN;
            return -1;
        }
        if (*p != '/') {
            const char* q;
            if (TFSXML_LIKELY(*p == ' ')) {
                TFSXML_KEEP_JUMP(p);
                p++;
            }
            if (!TFSXML_LIKELY((unsigned char)*p > ' ')) {
                /* Usually a line feed and an indentation */
                const char* const last = tfsxml_end(priv) - TFSXML_SHORT_ITEMS;
                while (tfsxml_is_space(*p)) {
                    if (p++ >= last) {
                        return tfsxml_attr_generic(priv, n, v);
                    }
                }
            }
            q = tfsxml_short_attr(p);
            if (TFSXML_LIKELY(q && *q == '=')) {
                size_t len = 0;
                unsigned flags = 0;
                *(const char* volatile*)&n->buf = p;
                n->len = (size_t)(q - p);
                n->flags = 0;
                q += 2;
                *(const char* volatile*)&v->buf = q;
                if (!TFSXML_LIKELY(TFSXML_LIKELY(q[-1] == '"') ? tfsxml_short_text(q, '"', &len, &flags) : q[-1] == '\'' && tfsxml_short_text(q, '\'', &len, &flags))) {
                    return tfsxml_attr_long(priv, n, v);
                }
                v->len = len;
                v->flags = flags;
                tfsxml_move(priv, q + len + 1);
                return 0;
            }
        }
        if (*p == '/' && p[1] == '>') {
            tfsxml_move(priv, p + 2);
            priv->flags = 0;
            return -1;
        }
    }
    return tfsxml_attr_generic(priv, n, v);
}

static TFSXML_GENERIC int tfsxml_value_generic(tfsxml_parser* priv, tfsxml_string* v) {
    if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
        return 1;
    }
    return (priv->flags & TFSXML_OPEN) ? tfsxml_content(priv, v) : -1;
}

int tfsxml_value(tfsxml_parser* priv, tfsxml_string* v) {
    /* Most usual case: short text followed by a tag */
    if (TFSXML_LIKELY(priv->len > TFSXML_SHORT + 1 && (priv->flags == TFSXML_OPEN || (priv->flags == (TFSXML_HEADER | TFSXML_OPEN) && *priv->buf == '>')))) {
        const char* const p = priv->buf + (priv->flags & TFSXML_HEADER);
        size_t len;
        unsigned flags;
        if (!tfsxml_short_text(p, '<', &len, &flags)) {
            tfsxml_move(priv, p);
            priv->flags = TFSXML_OPEN;
            return tfsxml_text_long(priv, v);
        }
        if (TFSXML_LIKELY(p[len + 1] != '!')) {
            *(const char* volatile*)&v->buf = p;
            v->len = len;
            v->flags = flags;
            tfsxml_move(priv, p + len);
            priv->flags = TFSXML_SKIP; /* The rest of the element content is skipped by the next call */
            return 0;
        }
    }
    return tfsxml_value_generic(priv, v);
}

static TFSXML_GENERIC int tfsxml_enter_generic(tfsxml_parser* priv) {
    if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
        return 1;
    }

    /* Previous element must not be finished, and the count of levels is limited */
    if (!(priv->flags & TFSXML_OPEN) || priv->depth >= TFSXML_DEPTH_MAX) {
        return -1;
    }
    priv->flags = 0;
    priv->depth += TFSXML_DEPTH_ONE;
    return 0;
}

int tfsxml_enter(tfsxml_parser* priv) {
    if (priv->flags == (TFSXML_HEADER | TFSXML_OPEN) && priv->len && *priv->buf == '>') {
        tfsxml_move(priv, priv->buf + 1);
        priv->flags = TFSXML_OPEN;
    }
    if (TFSXML_LIKELY(priv->flags == TFSXML_OPEN && priv->depth < TFSXML_DEPTH_MAX)) {
        priv->flags = 0;
        priv->depth += TFSXML_DEPTH_ONE;
        return 0;
    }
    return tfsxml_enter_generic(priv);
}

int tfsxml_leave(tfsxml_parser* priv) {
    tfsxml_uint64 level;

    if (!(priv->flags & TFSXML_LEAVING)) {
        /* An element must be entered */
        if (priv->depth < TFSXML_DEPTH_ONE) {
            return -1;
        }
        if ((priv->flags & TFSXML_HEADER) && tfsxml_leave_header(priv)) {
            return 1;
        }

        /* Current element, and previous element content if needed (not yet skipped or partially skipped) */
        level = tfsxml_level(priv) + 1;
        tfsxml_depth_decrease(priv);
        priv->flags |= TFSXML_LEAVING;
        return tfsxml_skip(priv, level);
    }
    return tfsxml_skip(priv, priv->checked);
}

/** -------------------------------------------------------------------------
        Handling the encoded XML block
------------------------------------------------------------------------- **/

/* Predefined entities, 8 bytes for each one: name, character, length of the reference. The first 2 characters of the name give the place in the table,
 * it is 0 if they are the same: the names at the places without entity are never found */
#define TFSXML_NO_ENTITY "\0\0\0\0\0\0\0\3"
static const char tfsxml_entities[] = "apos;\0'\6" "gt;\0\0\0>\4" "quot;\0\"\6" TFSXML_NO_ENTITY "lt;\0\0\0<\4" TFSXML_NO_ENTITY "amp;\0\0&\5" TFSXML_NO_ENTITY;
#define tfsxml_entity(p) (tfsxml_entities + (((p)[1] ^ (p)[2]) & 14) * 4)

/* Decode the entity or character reference at p ("&"), return the count of bytes or 0 if it is not valid. len is the length of the reference */
static TFSXML_GENERIC unsigned tfsxml_decode_reference(const char* p, const char* end, char* utf8, size_t* len) {
    const char* q;
    unsigned value = 0, i;
    if (end - p < 4) {
        return 0;
    }
    q = tfsxml_entity(p);
    *len = (size_t)q[7];
    for (i = 1; i < *len && i < (size_t)(end - p) && p[i] == q[i - 1]; i++) {
    }
    if (i == *len) {
        *utf8 = q[6];
        return 1;
    }
    if (*++p != '#') {
        return 0;
    }

    /* Character reference */
    q = p;
    while (q < end && *q != ';' && *q != '&' && *q != '<') {
        q++;
    }
    if (q == end || *q != ';') {
        return 0;
    }
    *len = (size_t)(q - p) + 2;
    p++;
    if (p < q && (*p | 0x20) == 'x') {
        if (++p == q) {
            return 0;
        }
        for (; p < q; p++) {
            const unsigned digit = (unsigned)(unsigned char)*p - '0', letter = ((unsigned)(unsigned char)*p | 0x20) - 'a';
            value = value << 4 | (digit <= 9 ? digit : letter + 10);
            if ((digit > 9 && letter > 5) || value > 0x10FFFF) {
                return 0;
            }
        }
    }
    else {
        for (; p < q; p++) {
            const unsigned digit = (unsigned)(unsigned char)*p - '0';
            value = value * 10 + digit;
            if (digit > 9 || value > 0x10FFFF) {
                return 0;
            }
        }
    }
    if (!value || (value >= 0xD800 && value <= 0xDFFF)) {
        return 0; /* Not a valid character */
    }

    /* UTF-8 */
    if (value < 0x80) {
        *utf8 = (char)value;
        return 1;
    }
    i = 1U + (value >= 0x800) + (value >= 0x10000); /* Count of bytes after the first one */
    for (q = utf8, utf8 += i; utf8 > q; utf8--) {
        *utf8 = (char)(0x80 | (value & 0x3F));
        value >>= 6;
    }
    *utf8 = (char)(0x780U >> i | value);
    return i + 1;
}

/* Return 1 if p, at "<", is the start of a CDATA section */
static int tfsxml_is_cdata(const char* p, const char* end) {
    return tfsxml_markup_start(&p, end) == tfsxml_state_cdata;
}

/* The length for func is an unsigned, so a long content is provided in several blocks */
static void tfsxml_provide(void* s, const char* buf, size_t len, void (*func)(void*, const char*, unsigned)) {
    const unsigned max = 1U << 30;
    for (; len > max; buf += max, len -= max) {
        func(s, buf, max);
    }
    func(s, buf, (unsigned)len);
}

void tfsxml_decode(void* s, const tfsxml_string* v, void (*func)(void*, const char*, unsigned)) {
    const char* p = v->buf;
    const char* begin = p;
    const char* end;
    int has_cdata_end = (v->flags & TFSXML_ENCODED) != TFSXML_REFERENCE;

    if (!(v->flags & TFSXML_ENCODED)) {
        tfsxml_provide(s, p, (size_t)v->len, func);
        return;
    }
    end = p + (size_t)v->len;
    while (p < end) {
        char utf8[4];
        const char* value = utf8;
        size_t value_len = 0, len = 0; /* len: length of the reference or CDATA section, 0 if there is none */
#ifdef TFSXML_WORD
        while (end - p >= TFSXML_BLOCK_SIZE && *p != '<') {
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
#endif
        while (p < end && *p != '&' && *p != '<') {
            p++;
        }
        if (p == end) {
            break;
        }
        if (*p == '&') {
            value_len = tfsxml_decode_reference(p, end, utf8, &len);
            len = value_len ? len : 0;
        }
        else if (has_cdata_end && tfsxml_is_cdata(p, end)) {
            const char* q = end - 1;
            value = p + 9;
            if (!(v->flags & TFSXML_CDATA) || q - value < 2 || q[-2] != ']' || q[-1] != ']' || *q != '>') {
                q = tfsxml_find_end(value, end, ']', 2);
            }
            if (q) {
                value_len = (size_t)(q - 2 - value);
                len = value_len + 12;
            }
            else {
                has_cdata_end = 0; /* Not searched again for next sections, there is none after them too */
            }
        }
        if (!len) {
            p++;
            continue;
        }
        if (p > begin) {
            tfsxml_provide(s, begin, (size_t)(p - begin), func);
        }
        if (value_len) {
            tfsxml_provide(s, value, value_len, func);
        }
        p += len;
        begin = p;
    }
    tfsxml_provide(s, begin, (size_t)(end - begin), func);
}

/** -------------------------------------------------------------------------
        Helper functions related to tfsxml_string
------------------------------------------------------------------------- **/

int tfsxml_strcmp_charp(tfsxml_string a, const char* b) {
    const unsigned char* p = (const unsigned char*)a.buf;
    const unsigned char* q = (const unsigned char*)b;
    size_t len = (size_t)a.len;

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

int tfsxml_strncmp_charp(tfsxml_string a, const char* b, tfsxml_uint64 n) {
    const unsigned char* p = (const unsigned char*)a.buf;
    const unsigned char* q = (const unsigned char*)b;
    size_t len = (size_t)a.len;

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
    size_t b_len = 0;
    while (b[b_len]) {
        b_len++;
    }
    if (!b_len) {
        return a;
    }

    /* Iterate string to be scanned */
    for (; a.len >= b_len; a.buf++, a.len--) {
        size_t i = 0;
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
static size_t tfsxml_prefix_end(tfsxml_string a) {
    size_t i = (size_t)a.len;
    while (i && a.buf[i - 1] != ':') {
        i--;
    }
    return i;
}

tfsxml_string tfsxml_local_name(tfsxml_string a) {
    size_t i = tfsxml_prefix_end(a);
    if (i) {
        a.buf += i;
        a.len -= i;
    }
    return a;
}

tfsxml_string tfsxml_prefix(tfsxml_string a) {
    size_t i = tfsxml_prefix_end(a);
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

static void tfsxml_copy(char* out, const char* in, size_t len) {
#ifdef TFSXML_WORD
    /* Most of contents are short: memcpy() with a constant size is not a call, and the blocks overlap each other for having few branches on the length */
#ifdef TFSXML_BLOCK_16
    if (len >= 16 && len <= 64) {
        const size_t c = len - 16, b = c < 32 ? c : 32, a = c < 16 ? c : 16;
        tfsxml_block x[4];
        TFSXML_LOAD_4(x, in, a, b, c);
        TFSXML_STORE_4(out, x, a, b, c);
        return;
    }
#else
    if (len >= 16 && len <= 64) {
        const char* const last = in + len - 8;
        memcpy(out + len - 8, last, 8);
        do {
            memcpy(out, in, 8);
            out += 8;
            in += 8;
        } while (in < last);
        return;
    }
#endif
    if (len > 64) {
        memcpy(out, in, len);
        return;
    }
    if (len >= 4) {
        const size_t a = len >> 3 << 2, last = len - 4;
        memcpy(out, in, 4);
        memcpy(out + a, in + a, 4);
        memcpy(out + last - a, in + last - a, 4);
        memcpy(out + last, in + last, 4);
        return;
    }
    if (len) {
        out[0] = in[0];
        out[len / 2] = in[len / 2];
        out[len - 1] = in[len - 1];
    }
#else
    for (; len; len--) {
        *out++ = *in++;
    }
#endif
}

struct tfsxml_buffer {
    char*         buf;
    tfsxml_uint64 size;
    size_t        len;
};

static void tfsxml_buffer_append(void* s, const char* buf, unsigned len) {
    struct tfsxml_buffer* b = (struct tfsxml_buffer*)s;
    if (b->len < b->size) {
        tfsxml_copy(b->buf + b->len, buf, (size_t)(len < b->size - b->len ? len : b->size - b->len));
    }
    b->len += len;
}

#ifdef TFSXML_WORD
/* Decode a content without CDATA section in a buffer having at least len + 1 bytes (the decoded content is never longer), copy and search are done at the
 * same time. Used for short contents, and for all of them if there is nothing better */
static size_t tfsxml_decode_direct(char* out, const char* p, size_t len) {
    const char* const out_begin = out;
    const char* const end = p + len;
    for (;;) {
        size_t utf8_len, reference_len;
#if !defined(TFSXML_BLOCK_16) || defined(TFSXML_AVX2) /* Else there are less than 16 bytes */
        while (end - p >= TFSXML_BLOCK_SIZE) {
            tfsxml_block x;
            tfsxml_mask found;
            TFSXML_LOAD(x, p);
            TFSXML_STORE(out, x);
            found = TFSXML_FIND(x, '&');
            if (found) {
                p += TFSXML_FIRST(found);
                out += TFSXML_FIRST(found);
                break;
            }
            p += sizeof(x);
            out += sizeof(x);
        }
#endif
        while (p < end && *p != '&') {
            *out++ = *p++;
        }
        if (p == end) {
            break;
        }
        utf8_len = tfsxml_decode_reference(p, end, out, &reference_len);
        if (!utf8_len) {
            *out = '&'; /* Not valid: it is kept */
            utf8_len = reference_len = 1;
        }
        out += utf8_len;
        p += reference_len;
    }
    *out = '\0';
    return (size_t)(out - out_begin);
}
#endif

#ifdef TFSXML_BLOCK_16
#ifdef TFSXML_AVX2
#define TFSXML_STORE_32(p, x) _mm256_storeu_si256((__m256i*)(void*)(p), x)
#define TFSXML_LOAD_64(x, p)  ((x)[0] = TFSXML_LOAD_32(p), (x)[1] = TFSXML_LOAD_32((p) + 32))
#define TFSXML_STORE_64(p, x) (TFSXML_STORE_32(p, (x)[0]), TFSXML_STORE_32((p) + 32, (x)[1]))
#define TFSXML_FIND_ALL(x)    (TFSXML_FIND_32((x)[0], ampersand) | (tfsxml_uint64)TFSXML_FIND_32((x)[1], ampersand) << 32)
#define TFSXML_FIND_64(x)     TFSXML_FIND_ALL(x)
#else
#define TFSXML_LOAD_64(x, p)  TFSXML_LOAD_4(x, p, 16, 32, 48)
#define TFSXML_STORE_64(p, x) TFSXML_STORE_4(p, x, 16, 32, 48)
#define TFSXML_FIND_ALL(x)    tfsxml_find_in_blocks(x, '&')
#define TFSXML_FIND_64(x)     (TFSXML_MASK(TFSXML_SAME_4(x, '&')) ? TFSXML_FIND_ALL(x) : 0) /* Faster if there is nothing */
#endif
/* Decode a reference without call if it is a usual entity, return its length. 9 bytes are read */
static TFSXML_INLINE size_t tfsxml_decode_usual(const char* p, const char* end, char** out) {
    const char* const entity = tfsxml_entity(p);
    tfsxml_uint64 u, v;
    size_t reference_len = (size_t)entity[7];
    unsigned utf8_len;
    memcpy(&u, p + 1, 8);
    memcpy(&v, entity, 8);
    if (TFSXML_LIKELY(!((u ^ v) << (72 - 8 * reference_len)))) {
        *(*out)++ = entity[6];
        return reference_len;
    }
    utf8_len = tfsxml_decode_reference(p, end, *out, &reference_len);
    *out += utf8_len ? utf8_len : 1; /* Not valid: "&" is kept, it is already copied */
    return utf8_len ? reference_len : 1;
}

/* Same with 64 bytes at once, len is at least 16
 *
 * The place of the references and the length can not be predicted, so there are few branches: 64 bytes are always copied. For that, the last bytes are
 * read from a copy of them followed by zeros (tail), and written in another place if there is no room after the decoded content (has_room is 0). Same for
 * the search: what is found in the last bytes is known before, with the end of the content, and what is found is kept for the next references */
#ifdef TFSXML_AVX2
TFSXML_AVX2
#endif
static size_t tfsxml_decode_blocks(char* out, const char* p, size_t len, int has_room) {
    const char* const out_begin = out;
    const char* const end = p + len;
    const char* block = p; /* found is relative to it, so the place of a reference does not depend on the length of the previous one */
    const char* reference;
    char tail[128], small[128];
    char* const tail_end = tail + (len < 64 ? len : 64);
    char* real_out = NULL;
    tfsxml_uint64 found = 0, last; /* A bit per byte, from block for found, in the last bytes for last */
    unsigned last_len, count;      /* last_len is 63 at most because there is also a bit for the end */
#ifdef TFSXML_AVX2
    const __m256i ampersand = _mm256_set1_epi8('&');
    __m256i x[2];
#else
    tfsxml_block x[4];
#endif
    memset(tail_end, 0, 64);
    if (len >= 64) {
        TFSXML_LOAD_64(x, end - 64);
        TFSXML_STORE_64(tail, x);
        last = TFSXML_FIND_ALL(x) >> 1;
        last_len = 63;
        while (end - p >= 64) {
            TFSXML_LOAD_64(x, p);
            TFSXML_STORE_64(out, x);
            if (!found) {
                block = p;
                found = TFSXML_FIND_64(x);
                if (!found) {
                    p += 64;
                    out += 64;
                    continue;
                }
            }
            reference = block + tfsxml_first_bit(found);
            found &= found - 1;
            out += reference - p;
            p = reference;
            if (end - p < 9) {
                break;
            }
            p += tfsxml_decode_usual(p, end, &out);
        }
    }
    else {
        /* The blocks overlap each other */
        const unsigned c = (unsigned)len - 16, b = c < 32 ? c : 32, a = c < 16 ? c : 16;
        tfsxml_block y[4];
        last_len = (unsigned)len;
        TFSXML_LOAD_4(y, p, a, b, c);
        TFSXML_STORE_4(tail, y, a, b, c);
#ifdef TFSXML_NEON
        last = tfsxml_find_in_blocks(y, '&');
        last = (last & 0xFFFF) | (last >> 16 & 0xFFFF) << a | (last >> 32 & 0xFFFF) << b | last >> 48 << c;
#else
        last = TFSXML_FIND(y[0], '&') | (tfsxml_uint64)TFSXML_FIND(y[1], '&') << a | (tfsxml_uint64)TFSXML_FIND(y[2], '&') << b | (tfsxml_uint64)TFSXML_FIND(y[3], '&') << c;
#endif
    }

    /* The last bytes */
    count = (unsigned)(end - p);
    found = last >> (last_len - count) | (tfsxml_uint64)1 << count;
    p = tail_end - count;
    block = p;
    if (!has_room) {
        real_out = out;
        out = small;
    }
    for (;;) {
        TFSXML_LOAD_64(x, p);
        TFSXML_STORE_64(out, x);
        reference = block + tfsxml_first_bit(found);
        found &= found - 1;
        out += reference - p;
        p = reference;
        if (p == tail_end) {
            break;
        }
        p += tfsxml_decode_usual(p, tail_end, &out);
    }
    if (real_out) {
        count = (unsigned)(out - small);
        tfsxml_copy(real_out, small, count);
        out = real_out + count;
    }
    *out = '\0';
    return (size_t)(out - out_begin);
}
#endif

tfsxml_uint64 tfsxml_decode_buffer(char* buf, tfsxml_uint64 size, const tfsxml_string* v) {
    struct tfsxml_buffer b;
#ifdef TFSXML_WORD
    if ((v->flags & TFSXML_ENCODED) == TFSXML_REFERENCE && size > v->len) {
#ifdef TFSXML_AVX2
        if (v->len >= 16 && tfsxml_has_avx2()) {
            return tfsxml_decode_blocks(buf, v->buf, (size_t)v->len, size - v->len >= 64);
        }
#elif defined(TFSXML_BLOCK_16)
        if (v->len >= 16) {
            return tfsxml_decode_blocks(buf, v->buf, (size_t)v->len, size - v->len >= 64);
        }
#endif
        return tfsxml_decode_direct(buf, v->buf, (size_t)v->len);
    }
#endif
    b.buf = buf;
    b.size = size;
    b.len = 0;
    if (!(v->flags & TFSXML_ENCODED)) {
        tfsxml_provide(&b, v->buf, (size_t)v->len, tfsxml_buffer_append);
    }
    else if (v->len) {
        tfsxml_decode(&b, v, tfsxml_buffer_append);
    }
    if (size) {
        buf[(size_t)(b.len < size ? b.len : size - 1)] = '\0';
    }
    return b.len;
}

/* Comparison of decoded content, s points to what remains to compare, NULL if different */
static void tfsxml_compare_append(void* s, const char* buf, unsigned len) {
    const char** expected = (const char**)s;
    for (; len && *expected; buf++, len--) {
        *expected = **expected && *buf == **expected ? *expected + 1 : NULL;
    }
}

int tfsxml_equal(tfsxml_string a, const char* b) {
    size_t i;
    if (!a.buf) {
        return 0;
    }
    if (a.flags & TFSXML_ENCODED) {
        tfsxml_decode(&b, &a, tfsxml_compare_append);
        return b && !*b;
    }
    for (i = 0; i < a.len; i++) {
        if (!b[i] || a.buf[i] != b[i]) {
            return 0;
        }
    }
    return !b[i];
}

tfsxml_type_t (tfsxml_type)(const tfsxml_string* n) {
    return (tfsxml_type_t)(n->flags >> TFSXML_TYPE_OFFSET);
}

/** -------------------------------------------------------------------------
        Conversion to numbers and booleans
------------------------------------------------------------------------- **/

/* Decoded content of a number or a boolean, without its surrounding whitespaces */
struct tfsxml_number {
    char     buf[64];
    unsigned len;       /* More than the size of buf if the content is not a number: too long, or whitespaces inside */
    int      has_space; /* There are whitespaces after what is in buf */
};

static void tfsxml_number_append(void* s, const char* buf, unsigned len) {
    struct tfsxml_number* number = (struct tfsxml_number*)s;
    for (; len && number->len <= sizeof(number->buf); buf++, len--) {
        if (tfsxml_is_space(*buf)) {
            number->has_space = number->len != 0;
        }
        else if (number->has_space || number->len == sizeof(number->buf)) {
            number->len = sizeof(number->buf) + 1;
        }
        else {
            number->buf[number->len++] = *buf;
        }
    }
}

/* Text without surrounding whitespaces, decoded in number if needed. Return NULL if it is not available */
static const char* tfsxml_number_text(const tfsxml_string* v, struct tfsxml_number* number, const char** end) {
    const char* p = v->buf;
    size_t len = (size_t)v->len;
    if (!p) {
        return NULL;
    }
    if (v->flags & TFSXML_ENCODED) {
        number->len = 0;
        number->has_space = 0;
        tfsxml_decode(number, v, tfsxml_number_append);
        *end = number->buf + number->len;
        return number->len <= sizeof(number->buf) ? number->buf : NULL;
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
static int tfsxml_get_integer(const tfsxml_string* v, tfsxml_uint64* value, int* negative) {
    struct tfsxml_number number;
    const char* end;
    const char* p = tfsxml_number_text(v, &number, &end);
    tfsxml_uint64 result = 0;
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
        if (digit > 9 || result > (~(tfsxml_uint64)0 - digit) / 10) {
            return -1;
        }
        result = result * 10 + digit;
    }
    *value = result;
    return 0;
}

int tfsxml_to_uint64(const tfsxml_string* v, tfsxml_uint64* result) {
    tfsxml_uint64 value;
    int negative;
    if (tfsxml_get_integer(v, &value, &negative) || (negative && value)) {
        return -1;
    }
    *result = value;
    return 0;
}

int tfsxml_to_int64(const tfsxml_string* v, tfsxml_int64* result) {
    const tfsxml_uint64 max = ~(tfsxml_uint64)0 >> 1;
    tfsxml_uint64 value;
    int negative;
    if (tfsxml_get_integer(v, &value, &negative) || value > max + (negative ? 1 : 0)) {
        return -1;
    }
    *result = negative && value ? -(tfsxml_int64)(value - 1) - 1 : (tfsxml_int64)value;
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
static double tfsxml_make_double(char* digits, size_t count, long exponent) {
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
    size_t i;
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
    tfsxml_uint64 mantissa = 0;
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
    tfsxml_uint64 mantissa = 0;
#endif
    struct tfsxml_number number;
    const char* end;
    const char* p = tfsxml_number_text(v, &number, &end);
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
        size_t i = 0;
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
    struct tfsxml_number number;
    const char* end;
    const char* p = tfsxml_number_text(v, &number, &end);
    tfsxml_string text;
    if (!p) {
        return -1;
    }
    text.buf = p;
    text.len = (size_t)(end - p);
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

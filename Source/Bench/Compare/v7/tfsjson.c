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
 * priv flags:
 * 0: an element was announced by tfsjson_next, its value is not consumed
 * 1: an element was consumed at the current level, a comma is expected before the next one
 * 2: the type of the current level is not known: root, or too many levels were entered since
 * 3: skipping is in progress and is inside a string
 * 4-26: skipping is in progress, count of brackets to close
 * 27-29: more data is needed for a long item (not consumed), what is at the position to resume from (enum tfsjson_resume_kind)
 * 30: if a long string is resumed, an escape sequence was found
 * So there is only bit 0 or 1, or nothing, in the most usual cases
 *
 * priv depth:
 * 0: no more data after the buffer (tfsjson_finish)
 * 1-10: count of entered elements
 *
 * priv types: types of the last entered elements (1 for an array, 0 for an object), the last one is the lowest bit,
 * the highest set bit is not a type but the end of the list (types of the other ones are forgotten)
 *
 * priv known: if a long item is resumed, length already checked,
 * else, with AVX2, places of the quotes and backslashes from the start of the announced value (0 if not known, 1 if it is a string which is not short)
 *
 * priv strings: 1 if the last string of an array is not short, the next ones are probably similar (only for choosing the fastest code, with AVX2)
 *
 * priv after: if a long name is resumed, its length,
 * else, with AVX2, probable address of the element following the announced value: after the next quote if this value is a string,
 * else before the next name (whitespaces included, supposed to be as many as before the current name).
 * It is only compared with the real address, see tfsjson_position()
 */
#define TFSJSON_FLAG_IS_PENDING     (1U << 0)
#define TFSJSON_FLAG_NEED_COMMA     (1U << 1)
#define TFSJSON_FLAG_NO_TYPE        (1U << 2)
#define TFSJSON_FLAG_IS_IN_STRING   (1U << 3)
#define TFSJSON_SKIP_ONE            (1U << 4)
#define TFSJSON_SKIP_MASK           (0x7FFFFFU << 4)
#define TFSJSON_RESUME_ONE          (1U << 27)
#define TFSJSON_RESUME_ENCODED      (1U << 30)
#define TFSJSON_RESUME_MASK         (15U << 27)

#define TFSJSON_FINISHED            1U
#define TFSJSON_DEPTH_ONE           2U
#define TFSJSON_DEPTH_MAX           (1023U * TFSJSON_DEPTH_ONE)

#ifndef TFSJSON_TYPES_LAST
    #define TFSJSON_TYPES_LAST      (1U << 31)
#endif

#define TFSJSON_IS_SKIPPING         (TFSJSON_FLAG_IS_IN_STRING | TFSJSON_SKIP_MASK)

/* What is at the position to resume from */
enum tfsjson_resume_kind {
    tfsjson_resume_none,
    tfsjson_resume_value,  /* tfsjson_value: string or number */
    tfsjson_resume_name,   /* tfsjson_next: name */
    tfsjson_resume_before, /* tfsjson_next: spaces before the colon */
    tfsjson_resume_after   /* tfsjson_next: spaces after the colon */
};

/*
 * name / value flags :
 * 0: must be decoded
 * 1-3: type
 */
#define TFSJSON_LAYOUT_ONE (1U << 4)
#define TFSJSON_FLAG_MUST_BE_DECODED TFSJSON_ENCODED

/* Flag of a closing bracket which is after a comma, only for the simdjson compatibility layer (it is not set if the content is provided by parts) */
#define TFSJSON_LAST_COMMA TFSJSON_LAYOUT_ONE

#define tfsjson_is_space(c) ((c) == ' ' || (c) == '\n' || (c) == '\r' || (c) == '\t')

/* End of the available content. Lengths are 64-bit integers also in a 32-bit program, there the ones of what is in memory are converted to size_t:
 * it is needed for pointers, and faster */
static const char* tfsjson_end(const tfsjson_parser* priv) {
    return priv->buf + (size_t)priv->len;
}

static void tfsjson_next_char(tfsjson_parser* priv) {
    priv->buf++;
    priv->len = (size_t)priv->len - 1;
}

static void tfsjson_move(tfsjson_parser* priv, const char* p) {
    priv->len = (size_t)priv->len - (size_t)(p - priv->buf);
    priv->buf = p;
}

/* LIKELY: usual case, it has no jump (each jump breaks the reading of the instructions). GENERIC: function handling all the cases, called if the short
 * code for the most usual ones is not enough, it must not slow down this short code. COLD: same, and seldom called. KEEP_JUMP: in the code after a
 * condition, the compiler can not replace the jump by a conditional move of x, so what follows does not wait for x if the processor predicts the jump */
#if defined(__GNUC__)
    #define TFSJSON_LIKELY(x) __builtin_expect(!!(x), 1)
    #define TFSJSON_GENERIC __attribute__((noinline))
    #define TFSJSON_COLD __attribute__((noinline, cold))
    #define TFSJSON_INLINE __inline__ __attribute__((always_inline))
    #define TFSJSON_KEEP_JUMP(x) __asm__("" : "+r"(x))
#elif defined(_MSC_VER)
    #include <intrin.h>
    #define TFSJSON_LIKELY(x) (x)
    #define TFSJSON_GENERIC __declspec(noinline)
    #define TFSJSON_COLD __declspec(noinline)
    #define TFSJSON_INLINE __forceinline
    #define TFSJSON_KEEP_JUMP(x) _ReadWriteBarrier()
#else
    #define TFSJSON_LIKELY(x) (x)
    #define TFSJSON_GENERIC
    #define TFSJSON_COLD
    #define TFSJSON_INLINE
    #define TFSJSON_KEEP_JUMP(x) (void)0
#endif

/* Words of 8 bytes: several characters are searched in 8 bytes at once, without branch on each byte
 * Used only if it is fast: 64-bit little endian processors or WebAssembly, and a compiler known for replacing memcpy() by a single load */
#if !defined(TFSJSON_NO_WORD) && !defined(TFSJSON_NO_LIBC) && ((defined(__GNUC__) && (defined(__LP64__) || defined(__wasm__)) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__) \
    || (defined(__GNUC__) && defined(_WIN64)) || (defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))))
    #define TFSJSON_WORD
    #if defined(__GNUC__)
        /* No useless conversion if the mask has 32 bits */
        #define tfsjson_first_bit(mask) ((unsigned)(sizeof(mask) <= 4 ? __builtin_ctz((unsigned)(mask)) : __builtin_ctzll(mask)))
    #else
        static __forceinline unsigned tfsjson_first_bit(tfsjson_uint64 mask) {
            unsigned long i;
            _BitScanForward64(&i, mask);
            return (unsigned)i;
        }
    #endif
    /* The highest bit of a byte is set if the byte is c. Bytes after the first one found may be wrong */
    #define TFSJSON_ALL(c)      (~(tfsjson_uint64)0 / 0xFF * (unsigned char)(c))
    #define TFSJSON_ZERO(x)     (((x) - TFSJSON_ALL(1)) & ~(x) & TFSJSON_ALL(0x80))
    #define TFSJSON_EQUAL(x, c) TFSJSON_ZERO((x) ^ TFSJSON_ALL(c))
    /* Same for 2 ASCII characters */
    #define TFSJSON_EQUAL_2(x, a, b) (((((x) ^ TFSJSON_ALL(a)) - TFSJSON_ALL(1)) | (((x) ^ TFSJSON_ALL(b)) - TFSJSON_ALL(1))) & ~(x) & TFSJSON_ALL(0x80))
#endif

/* Blocks: 16 bytes with SSE2 or NEON, available with all the x86-64 or ARM64 processors, or with WebAssembly SIMD, else words of 8 bytes
 * A mask is not 0 if a byte is found, TFSJSON_FIRST() is the position of the first one */
#if defined(TFSJSON_WORD) && defined(__wasm_simd128__)
    #define TFSJSON_SIMD128
    #include <wasm_simd128.h>
    typedef v128_t tfsjson_block;
    typedef unsigned tfsjson_mask;
    #define TFSJSON_LOAD(x, p)        ((x) = wasm_v128_load(p))
    #define TFSJSON_STORE(p, x)       wasm_v128_store(p, x)
    #define TFSJSON_SAME(x, c)        wasm_i8x16_eq(x, wasm_i8x16_splat(c))
    #define TFSJSON_OR(x, y)          wasm_v128_or(x, y)
    #define TFSJSON_MASK(x)           ((unsigned)wasm_i8x16_bitmask(x))
    #define TFSJSON_OTHERS(x)         (TFSJSON_MASK(x) ^ 0xFFFF)
    #define TFSJSON_FOLD(x)           wasm_v128_or(x, wasm_i8x16_splat(0x20))
    #define TFSJSON_FIRST(mask)       tfsjson_first_bit(mask)
#elif defined(TFSJSON_WORD) && !defined(TFSJSON_NO_SSE2) && (defined(__SSE2__) || (defined(_M_X64) && !defined(_M_ARM64EC)))
    #define TFSJSON_SSE2
    #include <emmintrin.h>
    typedef __m128i tfsjson_block;
    typedef unsigned tfsjson_mask;
    #define TFSJSON_LOAD(x, p)        ((x) = _mm_loadu_si128((const __m128i*)(const void*)(p)))
    #define TFSJSON_STORE(p, x)       _mm_storeu_si128((__m128i*)(void*)(p), x)
    #define TFSJSON_SAME(x, c)        _mm_cmpeq_epi8(x, _mm_set1_epi8(c))
    #define TFSJSON_OR(x, y)          _mm_or_si128(x, y)
    #define TFSJSON_MASK(x)           ((unsigned)_mm_movemask_epi8(x))
    #define TFSJSON_OTHERS(x)         (TFSJSON_MASK(x) ^ 0xFFFF)
    #define TFSJSON_FOLD(x)           _mm_or_si128(x, _mm_set1_epi8(0x20))
    #define TFSJSON_FIRST(mask)       tfsjson_first_bit(mask)
#elif defined(TFSJSON_WORD) && !defined(TFSJSON_NO_NEON) && ((defined(__aarch64__) && defined(__ARM_NEON)) || (defined(_MSC_VER) && defined(_M_ARM64)))
    #define TFSJSON_NEON
    #include <arm_neon.h>
    typedef uint8x16_t tfsjson_block;
    typedef tfsjson_uint64 tfsjson_mask; /* 4 bits per byte */
    #define TFSJSON_MASK(x)           vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(x), 4)), 0)
    #define TFSJSON_OTHERS(x)         (~TFSJSON_MASK(x))
    #define TFSJSON_LOAD(x, p)        ((x) = vld1q_u8((const unsigned char*)(p)))
    #define TFSJSON_STORE(p, x)       vst1q_u8((unsigned char*)(p), x)
    #define TFSJSON_SAME(x, c)        vceqq_u8(x, vdupq_n_u8((unsigned char)(c)))
    #define TFSJSON_OR(x, y)          vorrq_u8(x, y)
    #define TFSJSON_FOLD(x)           vorrq_u8(x, vdupq_n_u8(0x20))
    #define TFSJSON_FIRST(mask)       (tfsjson_first_bit(mask) >> 2)
#elif defined(TFSJSON_WORD)
    typedef tfsjson_uint64 tfsjson_block;
    typedef tfsjson_uint64 tfsjson_mask;
    #define TFSJSON_LOAD(x, p)        memcpy(&(x), p, 8)
    #define TFSJSON_STORE(p, x)       memcpy(p, &(x), 8)
    #define TFSJSON_SAME(x, c)        TFSJSON_EQUAL(x, c)
    #define TFSJSON_OR(x, y)          ((x) | (y))
    #define TFSJSON_MASK(x)           (x)
    #define TFSJSON_FIRST(mask)       (tfsjson_first_bit(mask) >> 3)
#endif
#ifdef TFSJSON_WORD
    #define TFSJSON_FIND(x, c)        TFSJSON_MASK(TFSJSON_SAME(x, c))
    #define TFSJSON_FIND_2(x, a, b)   TFSJSON_MASK(TFSJSON_OR(TFSJSON_SAME(x, a), TFSJSON_SAME(x, b)))
#endif
#if defined(TFSJSON_SSE2) || defined(TFSJSON_NEON) || defined(TFSJSON_SIMD128)
    #define TFSJSON_BLOCK_16
    #define TFSJSON_MASK_BITS         (sizeof(tfsjson_mask) == 8 ? 4 : 1) /* Per byte */
    /* 4 blocks, the first one at p and the other ones at the offsets a, b and c */
    #define TFSJSON_LOAD_4(x, p, a, b, c)  (TFSJSON_LOAD((x)[0], p), TFSJSON_LOAD((x)[1], (p) + (a)), TFSJSON_LOAD((x)[2], (p) + (b)), TFSJSON_LOAD((x)[3], (p) + (c)))
    #define TFSJSON_STORE_4(p, x, a, b, c) (TFSJSON_STORE(p, (x)[0]), TFSJSON_STORE((p) + (a), (x)[1]), TFSJSON_STORE((p) + (b), (x)[2]), TFSJSON_STORE((p) + (c), (x)[3]))
    #define TFSJSON_SAME_4(x, c)      TFSJSON_OR(TFSJSON_OR(TFSJSON_SAME((x)[0], c), TFSJSON_SAME((x)[1], c)), TFSJSON_OR(TFSJSON_SAME((x)[2], c), TFSJSON_SAME((x)[3], c)))
#endif
#ifdef TFSJSON_WORD
    #define TFSJSON_BLOCK_SIZE        ((int)sizeof(tfsjson_block))
#endif

/* AVX2 (32 bytes) for the members of an object (name and value in a single step), for long contents and for decoding
 * Used if the processor has it, this is checked at runtime. Else the content is handled only by the SSE2 code, with same results */
#if defined(TFSJSON_SSE2) && !defined(TFSJSON_NO_AVX2)
    #if defined(__AVX2__) && ((defined(__BMI__) && defined(__BMI2__)) || (defined(_MSC_VER) && !defined(__clang__)))
        #define TFSJSON_AVX2
        #define tfsjson_has_avx2() 1
        #define tfsjson_detect()
    #elif defined(__GNUC__) && ((defined(__clang__) && __clang_major__ >= 4) || (!defined(__clang__) && __GNUC__ >= 8))
        #define TFSJSON_AVX2 __attribute__((target("avx2,bmi,bmi2")))
        #define tfsjson_cpuid(info, leaf) __asm__ __volatile__("cpuid" : "=a"(info[0]), "=b"(info[1]), "=c"(info[2]), "=d"(info[3]) : "a"(leaf), "c"(0))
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
static int tfsjson_known = 0; /* 1: no, 2: yes. Several threads may set it, to the same value */
#define tfsjson_has_avx2() (tfsjson_get(tfsjson_known) == 2)
static void tfsjson_detect(void) {
    unsigned info[4];
    int result = 1;
    if (tfsjson_get(tfsjson_known)) {
        return;
    }
    tfsjson_cpuid(info, 0);
    if (info[0] >= 7) {
        tfsjson_cpuid(info, 1);
        if ((info[2] & 0x18000000) == 0x18000000 && (tfsjson_xgetbv() & 6) == 6) { /* AVX, and its registers are saved by the system */
            tfsjson_cpuid(info, 7);
            if ((info[1] & 0x128) == 0x128) { /* BMI1, AVX2, BMI2 */
                result = 2;
            }
        }
    }
    tfsjson_set(tfsjson_known, result);
}
#endif
#ifdef TFSJSON_AVX2
#include <immintrin.h>
#define TFSJSON_LOAD_32(p)    _mm256_loadu_si256((const __m256i*)(const void*)(p))
#define TFSJSON_FIND_32(x, c) ((unsigned)_mm256_movemask_epi8(_mm256_cmpeq_epi8(x, c)))
#endif

/* First character which is not a whitespace in [p, end), end if not found */
static const char* tfsjson_skip_spaces(const char* p, const char* end) {
    if (p < end && (unsigned char)*p > ' ') {
        return p;
    }
#if defined(TFSJSON_BLOCK_16)
    while (end - p >= 16) {
        tfsjson_block x;
        tfsjson_mask others;
        TFSJSON_LOAD(x, p);
        others = TFSJSON_OTHERS(TFSJSON_OR(TFSJSON_OR(TFSJSON_SAME(x, ' '), TFSJSON_SAME(x, '\n')), TFSJSON_OR(TFSJSON_SAME(x, '\t'), TFSJSON_SAME(x, '\r'))));
        if (others) {
            return p + TFSJSON_FIRST(others);
        }
        p += 16;
    }
#elif defined(TFSJSON_WORD)
    /* A line feed followed by an indentation is usual */
    if (p < end && tfsjson_is_space(*p)) {
        p++;
        while (end - p >= 8) {
            tfsjson_uint64 x;
            memcpy(&x, p, 8);
            x ^= TFSJSON_ALL(' ');
            if (x) {
                p += tfsjson_first_bit(x) >> 3;
                break;
            }
            p += 8;
        }
    }
#endif
    while (p < end && (unsigned char)*p <= ' ' && tfsjson_is_space(*p)) {
        p++;
    }
    return p;
}

/* Type of a value from its first character, a table avoids branches which can not be predicted */
static unsigned tfsjson_type_from_char(char c) {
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
    return types[(unsigned char)c];
}

/* More data is needed for the item at priv->buf, which is already checked until p. If it is a name, its length and its flags. Return 1 */
static TFSJSON_COLD int tfsjson_suspend(tfsjson_parser* priv, unsigned kind, const char* p, size_t len, unsigned flags) {
    priv->flags = (priv->flags & ~TFSJSON_RESUME_MASK) | kind * TFSJSON_RESUME_ONE | flags * TFSJSON_RESUME_ENCODED;
    priv->known = (size_t)(p - priv->buf);
    priv->after = len;
    return 1;
}

/* What is resumed, tfsjson_resume_none if there is nothing (or if the caller provided less data than before) */
static unsigned tfsjson_resumed(const tfsjson_parser* priv) {
    return (size_t)priv->known <= (size_t)priv->len ? (priv->flags & TFSJSON_RESUME_MASK) / TFSJSON_RESUME_ONE & 7 : (unsigned)tfsjson_resume_none;
}

#ifdef TFSJSON_WORD
/* Bytes after an odd count of backslashes, in 64 bytes. escaped is 1 if the first byte is escaped by the previous block, updated for the next one */
static TFSJSON_INLINE tfsjson_uint64 tfsjson_find_escaped(tfsjson_uint64 backslashes, tfsjson_uint64* escaped) {
    tfsjson_uint64 result = backslashes << 1 | *escaped;
    if (backslashes & result) {
        /* Consecutive backslashes (same method as simdjson) */
        const tfsjson_uint64 odd = TFSJSON_ALL(0xAA), starts = backslashes & ~*escaped;
        const tfsjson_uint64 codes = ((starts << 1 | odd) - starts) ^ odd;
        result = codes ^ (backslashes | *escaped);
        backslashes &= codes;
    }
    *escaped = backslashes >> 63;
    return result;
}
#endif

#ifdef TFSJSON_BLOCK_16
/* Bit i is set if byte i of the 4 blocks is c */
static tfsjson_uint64 tfsjson_find_in_64(const tfsjson_block* x, char c) {
#ifdef TFSJSON_NEON
    static const unsigned char bits[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
    const uint8x16_t bit = vld1q_u8(bits);
    const uint8x16_t low = vpaddq_u8(vandq_u8(TFSJSON_SAME(x[0], c), bit), vandq_u8(TFSJSON_SAME(x[1], c), bit));
    const uint8x16_t high = vpaddq_u8(vandq_u8(TFSJSON_SAME(x[2], c), bit), vandq_u8(TFSJSON_SAME(x[3], c), bit));
    const uint8x16_t sum = vpaddq_u8(low, high);
    return vgetq_lane_u64(vreinterpretq_u64_u8(vpaddq_u8(sum, sum)), 0);
#else
    return TFSJSON_FIND(x[0], c) | (tfsjson_uint64)TFSJSON_FIND(x[1], c) << 16 | (tfsjson_uint64)TFSJSON_FIND(x[2], c) << 32 | (tfsjson_uint64)TFSJSON_FIND(x[3], c) << 48;
#endif
}
#endif

/* Move *position, which is in a string and not escaped, to the closing quote. Return 0 if it is not found, *position is then the place to resume from.
 * TFSJSON_FLAG_MUST_BE_DECODED is set in flags if there is an escape sequence */
static int tfsjson_string_end(const char** position, const char* end, unsigned* flags) {
    const char* p = *position;
    for (;;) {
#ifdef TFSJSON_WORD
        while (end - p >= TFSJSON_BLOCK_SIZE) {
            tfsjson_block x;
            tfsjson_mask found;
            TFSJSON_LOAD(x, p);
            found = TFSJSON_FIND_2(x, '"', '\\');
            if (found) {
                p += TFSJSON_FIRST(found);
                break;
            }
            p += TFSJSON_BLOCK_SIZE;
        }
#endif
        while (p < end && *p != '"' && *p != '\\') {
            p++;
        }
        *position = p;
        if (p == end) {
            return 0;
        }
        if (*p == '"') {
            return 1;
        }
        *flags |= TFSJSON_FLAG_MUST_BE_DECODED;
        if (end - p < 2) {
            return 0; /* The escaped character is not yet available */
        }
        p += 2;
    }
}

#ifdef TFSJSON_BLOCK_16
/* Mask of the bytes which are not a digit, in 16 bytes. One bit per byte, so the first one is removed with mask & (mask - 1) */
static TFSJSON_INLINE tfsjson_mask tfsjson_find_not_digit(const char* p) {
#ifdef TFSJSON_NEON
    return TFSJSON_MASK(vcgtq_u8(vsubq_u8(vld1q_u8((const unsigned char*)p), vdupq_n_u8('0')), vdupq_n_u8(9))) & TFSJSON_ALL(0x11);
#elif defined(TFSJSON_SIMD128)
    return (unsigned)wasm_i8x16_bitmask(wasm_i8x16_gt(wasm_i8x16_add(wasm_v128_load(p), wasm_i8x16_splat(128 - '0')), wasm_i8x16_splat(-128 + 9)));
#else
    const __m128i x = _mm_add_epi8(_mm_loadu_si128((const __m128i*)(const void*)p), _mm_set1_epi8(128 - '0'));
    return (unsigned)_mm_movemask_epi8(_mm_cmpgt_epi8(x, _mm_set1_epi8(-128 + 9)));
#endif
}
#endif
#ifdef TFSJSON_NEON
/* A byte is 0 if it is a digit, in the 8 bytes at p. Bytes after the first one which is not a digit may be wrong */
static TFSJSON_INLINE tfsjson_uint64 tfsjson_find_not_digit_8(const char* p) {
    tfsjson_uint64 x;
    memcpy(&x, p, 8);
    x ^= TFSJSON_ALL('0');
    return (x | (x + TFSJSON_ALL(6))) & TFSJSON_ALL(0xF0);
}

/* Digits and decimals in the 16 bytes at p, the decimal separator must be in the first 8 ones: words are faster than NEON. Return 0 if the end of the number
 * is not there, else len is the count of characters */
static TFSJSON_INLINE int tfsjson_short_number(const char* p, size_t* len, unsigned* flags) {
    tfsjson_uint64 x = tfsjson_find_not_digit_8(p);
    if (!x) {
        return 0;
    }
    *len = tfsjson_first_bit(x) >> 3;
    if (p[*len] == '.') {
        unsigned decimals; /* With the separator */
        x = x >> (8 * *len) >> 8;
        if (!x) {
            x = tfsjson_find_not_digit_8(p + 8);
            if (!x) {
                return 0;
            }
            decimals = 8 - (unsigned)*len + (unsigned)(tfsjson_first_bit(x) >> 3);
        }
        /* 1 or 2 decimals are usual, there is no wait for the count if it is predicted */
        else if (!(x & 0xFF) && (x & 0xFF00)) {
            decimals = 2;
        }
        else if (!(x & 0xFFFF) && (x & 0xFF0000)) {
            decimals = 3;
        }
        else {
            decimals = 1 + (unsigned)(tfsjson_first_bit(x) >> 3);
        }
        *len += decimals;
        *flags += decimals * TFSJSON_LAYOUT_ONE;
    }
    return 1;
}
#endif

/* Not 0 if c may be in a number and is not a digit, i.e. "+" "-" "." "E" "e", or one of other characters which do not follow a number in a valid content */
#define tfsjson_is_exponent(c) ((((tfsjson_uint64)1 << 43 | (tfsjson_uint64)1 << 45 | (tfsjson_uint64)1 << 46 | (tfsjson_uint64)1 << 5 | (tfsjson_uint64)1 << 37) >> ((c) & 63)) & 1)

#ifdef TFSJSON_WORD
/* Bit i of a mask is set if byte i of 64 ones is a quote, a backslash, an opening bracket or a closing one */
typedef struct tfsjson_masks {
    tfsjson_uint64 quotes;
    tfsjson_uint64 backslashes;
    tfsjson_uint64 opened;
    tfsjson_uint64 closed;
} tfsjson_masks;

#ifndef TFSJSON_BLOCK_16
/* Bit i is set if byte i of the word is c */
static TFSJSON_INLINE tfsjson_uint64 tfsjson_find_in_8(tfsjson_uint64 x, char c) {
    x ^= TFSJSON_ALL(c);
    x = ~(((x & TFSJSON_ALL(0x7F)) + TFSJSON_ALL(0x7F)) | x) & TFSJSON_ALL(0x80); /* Same as TFSJSON_ZERO but right for all the bytes */
    return (x >> 7) * ((tfsjson_uint64)0x01020408 << 32 | 0x10204080) >> 56;
}
#endif

/* The bit 0x20 is ignored for the brackets: "[" and "{", "]" and "}" */
static TFSJSON_INLINE void tfsjson_find_all_in_64(const char* p, tfsjson_masks* m) {
#ifdef TFSJSON_BLOCK_16
    tfsjson_block x[4];
    TFSJSON_LOAD_4(x, p, 16, 32, 48);
    m->quotes = tfsjson_find_in_64(x, '"');
    m->backslashes = tfsjson_find_in_64(x, '\\');
    x[0] = TFSJSON_FOLD(x[0]);
    x[1] = TFSJSON_FOLD(x[1]);
    x[2] = TFSJSON_FOLD(x[2]);
    x[3] = TFSJSON_FOLD(x[3]);
    m->opened = tfsjson_find_in_64(x, '{');
    m->closed = tfsjson_find_in_64(x, '}');
#else
    int i;
    for (i = 56; i >= 0; i -= 8) {
        tfsjson_uint64 x;
        memcpy(&x, p + i, 8);
        m->quotes = m->quotes << 8 | tfsjson_find_in_8(x, '"');
        m->backslashes = m->backslashes << 8 | tfsjson_find_in_8(x, '\\');
        x |= TFSJSON_ALL(0x20);
        m->opened = m->opened << 8 | tfsjson_find_in_8(x, '{');
        m->closed = m->closed << 8 | tfsjson_find_in_8(x, '}');
    }
#endif
}

static unsigned tfsjson_count_bits(tfsjson_uint64 x) {
    x -= (x >> 1) & TFSJSON_ALL(0x55);
    x = (x & TFSJSON_ALL(0x33)) + ((x >> 2) & TFSJSON_ALL(0x33));
    return (unsigned)((((x + (x >> 4)) & TFSJSON_ALL(0x0F)) * TFSJSON_ALL(1)) >> 56);
}

/* Skip of the content by 64 bytes, without branch depending on the place of the quotes and brackets (same method as simdjson)
 * Stops after the last bracket to close, before 64 bytes having a backslash outside a string, and in long strings */
typedef struct tfsjson_skip_state {
    tfsjson_uint64 in_string; /* All bits are set if the next byte is in a string */
    tfsjson_uint64 escaped;   /* The first byte is escaped by the last one of the previous block */
    unsigned level;
    unsigned count;           /* Blocks without quote in a string */
} tfsjson_skip_state;

/* One block, from the place of the characters. Return the count of bytes to skip, less than 64 if it is the end, or 65 for stopping before the block */
static TFSJSON_INLINE unsigned tfsjson_skip_64(tfsjson_skip_state* s, tfsjson_uint64 quotes, tfsjson_uint64 backslashes, tfsjson_uint64 opened, tfsjson_uint64 closed) {
    tfsjson_uint64 inside, escaped = s->escaped;
    unsigned closed_count;
    if (backslashes | escaped) {
        quotes &= ~tfsjson_find_escaped(backslashes, &escaped);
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
        tfsjson_uint64 brackets = opened | closed;
        unsigned current = s->level;
        while (brackets) {
            const tfsjson_uint64 lowest = brackets & (~brackets + 1);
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
    s->in_string = inside >> 63 ? ~(tfsjson_uint64)0 : 0;
    s->escaped = escaped;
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
            (tfsjson_uint64)TFSJSON_FIND_32(y, quote) << 32 | TFSJSON_FIND_32(x, quote),
            (tfsjson_uint64)TFSJSON_FIND_32(y, backslash) << 32 | TFSJSON_FIND_32(x, backslash),
            (tfsjson_uint64)TFSJSON_FIND_32(y_fold, open) << 32 | TFSJSON_FIND_32(x_fold, open),
            (tfsjson_uint64)TFSJSON_FIND_32(y_fold, close) << 32 | TFSJSON_FIND_32(x_fold, close));
        if (skipped > 64) {
            break;
        }
        p += skipped;
    }
    *state = s;
    return p;
}
#endif

static const char* tfsjson_skip_blocks(const char* p, const char* end, unsigned* flags) {
    tfsjson_skip_state s;
    s.in_string = (*flags & TFSJSON_FLAG_IS_IN_STRING) ? ~(tfsjson_uint64)0 : 0;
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
        tfsjson_masks m = { 0, 0, 0, 0 };
        unsigned skipped;
        tfsjson_find_all_in_64(p, &m);
        skipped = tfsjson_skip_64(&s, m.quotes, m.backslashes, m.opened, m.closed);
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
#endif

/* First quote in [p, end), end if not found */
static const char* tfsjson_find_quote(const char* p, const char* end) {
#ifndef TFSJSON_NO_LIBC
#ifndef TFSJSON_WORD
    /* Short strings are not skipped by blocks, and memchr() is faster for long ones only */
    const char* const near_end = end - p > 16 ? p + 16 : end;
    for (; p < near_end; p++) {
        if (*p == '"') {
            return p;
        }
    }
#endif
    p = p < end ? (const char*)memchr(p, '"', (size_t)(end - p)) : NULL;
    return p ? p : end;
#else
    while (p < end && *p != '"') {
        p++;
    }
    return p;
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

/* Continue skipping until all brackets are closed */
static int tfsjson_skip_content(tfsjson_parser* priv) {
    const char* p = priv->buf;
    const char* end = tfsjson_end(priv);
    unsigned flags = priv->flags;
    int result = 0;

    while (flags & TFSJSON_IS_SKIPPING) {
#ifdef TFSJSON_WORD
        if (flags & TFSJSON_SKIP_MASK) {
            p = tfsjson_skip_blocks(p, end, &flags);
            if (!(flags & TFSJSON_IS_SKIPPING)) {
                break;
            }
        }
#endif
        if (flags & TFSJSON_FLAG_IS_IN_STRING) {
            const char* q = tfsjson_find_quote(p, end);
            while (q < end && tfsjson_is_escaped(p, q)) {
                q = tfsjson_find_quote(q + 1, end);
            }
            if (q == end) {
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
    const unsigned types = priv->types >> 1;
    priv->flags = TFSJSON_FLAG_NEED_COMMA;
    priv->depth -= TFSJSON_DEPTH_ONE;
    if (TFSJSON_LIKELY(types > 1)) {
        priv->types = types;
        return;
    }
    /* The type of the upper level is forgotten, or it is the root: it is known again with its next element */
    priv->types = 1;
    priv->flags = TFSJSON_FLAG_NEED_COMMA | TFSJSON_FLAG_NO_TYPE;
}

/* Skip the value of the announced element */
static int tfsjson_skip_value(tfsjson_parser* priv) {
    int result;

    if (!(priv->flags & TFSJSON_IS_SKIPPING)) {
        const char c = *priv->buf;
        if (c != '{' && c != '[') {
            tfsjson_string v;
            result = tfsjson_value(priv, &v);
            if (priv->flags & TFSJSON_RESUME_MASK) {
                /* Not complete, what is already checked is not needed, except the last character of a number */
                if (c == '"') {
                    priv->flags = (priv->flags & ~TFSJSON_RESUME_MASK) | TFSJSON_FLAG_IS_IN_STRING;
                    tfsjson_move(priv, priv->buf + (size_t)priv->known);
                }
                else {
                    tfsjson_move(priv, tfsjson_end(priv) - 1);
                    priv->known = 1;
                }
            }
            return result;
        }
        priv->flags += TFSJSON_SKIP_ONE;
        tfsjson_next_char(priv);
    }

    result = tfsjson_skip_content(priv);
    if (result) {
        return result;
    }
    priv->flags = (priv->flags & TFSJSON_FLAG_NO_TYPE) | TFSJSON_FLAG_NEED_COMMA;
    if (priv->depth < TFSJSON_DEPTH_ONE) {
        priv->flags |= TFSJSON_FLAG_NO_TYPE;
    }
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

int tfsjson_strncmp_charp(tfsjson_string a, const char* b, tfsjson_uint64 n) {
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
        size_t i = 0;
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

int tfsjson_init(tfsjson_parser* priv, const void* buf, tfsjson_uint64 len, unsigned version) {
    static const char bom[] = "\xEF\xBB\xBF";
    unsigned i;

    if (version != 0 || len != (size_t)len) { /* There is no buffer with such length in a 32-bit program */
        return -1;
    }

    priv->buf = (const char*)buf;
    priv->len = len;
    priv->flags = TFSJSON_FLAG_NO_TYPE;
    priv->depth = 0;
    priv->types = 1;
    priv->known = 0;
    priv->strings = 0;
    priv->after = 0;
#ifdef TFSJSON_AVX2
    tfsjson_detect();
#endif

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
    tfsjson_move(priv, tfsjson_skip_spaces(priv->buf, tfsjson_end(priv)));
    if (!priv->len) {
        return 1;
    }
    i = tfsjson_type_from_char(*priv->buf);
    if (i == TFSJSON_OBJECT || i == TFSJSON_ARRAY) {
        priv->flags = 0;
    }
    return i == TFSJSON_NONE ? -1 : 0;
}

int tfsjson_feed(tfsjson_parser* priv, const void* buf, tfsjson_uint64 len) {
    if (len < priv->len || len != (size_t)len) {
        return -1; /* The part not yet consumed is missing, or there is no buffer with such length */
    }
    priv->buf = (const char*)buf;
    priv->len = len;
    priv->depth &= ~TFSJSON_FINISHED;
    return 0;
}

int tfsjson_finish(tfsjson_parser* priv) {
    const char* p = priv->buf;
    const char* end = tfsjson_end(priv);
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
    unsigned kind, flags, type, comma = 0;

    *(const char* volatile*)&n->buf = NULL;
    n->len = 0;
    n->flags = 0;

    /* Skipping previous element, or finishing to leave the upper one, if needed */
    if (priv->flags & (TFSJSON_FLAG_IS_PENDING | TFSJSON_IS_SKIPPING)) {
        const int result = (priv->flags & TFSJSON_FLAG_IS_PENDING) ? tfsjson_skip_value(priv) : tfsjson_leave(priv);
        return result ? result : tfsjson_next(priv, n);
    }
    kind = tfsjson_resumed(priv);
    flags = (priv->flags & TFSJSON_RESUME_ENCODED) ? TFSJSON_FLAG_MUST_BE_DECODED : 0;
    priv->flags &= ~TFSJSON_RESUME_MASK;

    /* No comma between root values */
    if (priv->depth < TFSJSON_DEPTH_ONE) {
        priv->flags &= ~TFSJSON_FLAG_NEED_COMMA;
    }

    end = tfsjson_end(priv);
    p = tfsjson_skip_spaces(priv->buf, end);

    /* Separator */
    if (p < end && *p == ',' && (priv->flags & TFSJSON_FLAG_NEED_COMMA)) {
        comma = TFSJSON_LAST_COMMA;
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
    if (*p == '}' || *p == ']') {
        *(const char* volatile*)&n->buf = p;
        n->len = 1;
        n->flags = comma;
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
    if (priv->depth >= TFSJSON_DEPTH_ONE && ((priv->flags & TFSJSON_FLAG_NO_TYPE) || !(priv->types & 1))) {
        if (*p == '"') {
            const char* checked = p + (kind ? (size_t)priv->known : 1);
            size_t len = (size_t)priv->after;
            if (kind <= tfsjson_resume_name) {
                if (!tfsjson_string_end(&checked, end, &flags)) {
                    return tfsjson_suspend(priv, tfsjson_resume_name, checked, 0, flags);
                }
                len = (size_t)(checked++ - p) - 1;
                kind = tfsjson_resume_before;
            }
            checked = tfsjson_skip_spaces(checked, end);
            if (kind == tfsjson_resume_before && checked < end && *checked == ':') {
                checked = tfsjson_skip_spaces(checked + 1, end);
                kind = tfsjson_resume_after;
            }
            if (checked == end) {
                return tfsjson_suspend(priv, kind, checked, len, flags);
            }
            if (kind == tfsjson_resume_after) {
                *(const char* volatile*)&n->buf = p + 1;
                n->len = len;
                p = checked;
            }
            else {
                flags = 0;
            }
        }
        if (priv->flags & TFSJSON_FLAG_NO_TYPE) {
            /* The type of the current level is now known */
            priv->types = 2 | (n->buf ? 0 : 1);
            priv->flags &= ~TFSJSON_FLAG_NO_TYPE;
        }
    }

    /* Value */
    type = tfsjson_type_from_char(*p);
    if (type == TFSJSON_NONE) {
        *(const char* volatile*)&n->buf = NULL;
        n->len = 0;
        n->flags = 0;
        return -1; /* Malformed */
    }
    n->flags = flags | type << TFSJSON_TYPE_OFFSET;
    tfsjson_move(priv, p);
    priv->flags |= TFSJSON_FLAG_IS_PENDING;
    priv->known = 0;
    return 0;
}

#ifdef TFSJSON_WORD
/* Place of the first byte which is found, found is not 0 and has this count of bits for each byte
 * The length of a name or of an indentation is usually predicted by the processor, so jumps are used: what follows does not wait for this length.
 * WebAssembly, and x64 with MSVC, are faster with jumps only for the names in a block */
static TFSJSON_INLINE size_t tfsjson_first_jump(tfsjson_uint64 found, int bits) {
    size_t i = 0;
    #define TFSJSON_JUMP(count) \
        if (!(found & (((tfsjson_uint64)1 << (count) * bits) - 1))) { \
            TFSJSON_KEEP_JUMP(i); \
            i += count; \
            found >>= (count) * bits; \
        }
#if defined(__wasm__) || (defined(_M_X64) && !defined(__GNUC__))
    if (bits == 8) {
        return tfsjson_first_bit(found) / 8;
    }
#endif
    if (bits == 1) {
        TFSJSON_JUMP(8)
    }
    TFSJSON_JUMP(4)
    TFSJSON_JUMP(2)
    TFSJSON_JUMP(1)
    return i;
}

/* Short string: its end, or its first backslash, is searched in the 16 bytes at p (they must be available). Return 0 if it is not there, else len is its
 * place. Words are faster than NEON for that, because it has no instruction for having a mask */
static TFSJSON_INLINE int tfsjson_short_string(const char* p, size_t* len, int is_name) {
#if defined(TFSJSON_BLOCK_16) && !defined(TFSJSON_NEON)
    tfsjson_block x;
    tfsjson_mask found;
    TFSJSON_LOAD(x, p);
    found = TFSJSON_FIND_2(x, '"', '\\');
    if (!found) {
        return 0;
    }
    *len = is_name ? tfsjson_first_jump(found, 1) : TFSJSON_FIRST(found);
    return 1;
#else
    size_t i;
    for (i = 0; i < 16; i += 8) {
        tfsjson_uint64 x;
        memcpy(&x, p + i, 8);
        x = TFSJSON_EQUAL_2(x, '"', '\\');
        if (TFSJSON_LIKELY(x)) {
            *len = i + (is_name ? tfsjson_first_jump(x, 8) : tfsjson_first_bit(x) >> 3);
            return 1;
        }
    }
    return 0;
#endif
}

/* First character which is not a whitespace from p, at least 29 bytes are available
 * If it is not a whitespace, it is followed by at least 20 bytes, else less than 29 bytes are available or it is a control character */
static TFSJSON_INLINE const char* tfsjson_short_spaces(const tfsjson_parser* priv, const char* p) {
    for (;;) {
        if (TFSJSON_LIKELY(*p == '\n')) {
            tfsjson_uint64 x; /* 0 for a byte which is a space */
            p++;
            for (;;) {
                memcpy(&x, p, 8);
                x ^= TFSJSON_ALL(' ');
                if (TFSJSON_LIKELY(x)) {
                    break;
                }
                p += 8;
                if (tfsjson_end(priv) - p < 29) {
                    return p - 1;
                }
            }
            p += tfsjson_first_jump(x, 8);
        }
        else if (tfsjson_is_space(*p)) {
            p++;
        }
        else {
            return p;
        }
        if (TFSJSON_LIKELY((unsigned char)*p > ' ') || tfsjson_end(priv) - p < 29) {
            return p;
        }
    }
}

/* End of the current level, p is its closing bracket */
static TFSJSON_INLINE int tfsjson_close(tfsjson_parser* priv, tfsjson_string* n, const char* p) {
    *(const char* volatile*)&n->buf = p;
    n->len = 1;
    n->flags = 0;
    tfsjson_move(priv, p + 1);
    tfsjson_leave_level(priv);
    return -1;
}

/* What is after the previous element is not a comma, at least 1 byte is available */
static TFSJSON_INLINE int tfsjson_next_end(tfsjson_parser* priv, tfsjson_string* n) {
    const char* p = priv->buf;
    if ((unsigned char)*p <= ' ') {
        if (TFSJSON_LIKELY(priv->len >= 29)) {
            p = tfsjson_short_spaces(priv, p);
        }
        else {
            const char* const last = tfsjson_end(priv) - 1;
            while (p < last && tfsjson_is_space(*p)) {
                p++;
            }
        }
    }
    if ((*p | 0x20) != '}') { /* 0x20: also "]" */
        return tfsjson_next_generic(priv, n);
    }
    return tfsjson_close(priv, n, p);
}
#endif

#ifdef TFSJSON_AVX2
    #define TFSJSON_NEXT_MIN 72
#else
    #define TFSJSON_NEXT_MIN 40
#endif
#ifdef TFSJSON_WORD
/* Most usual case: name without escape sequence. p is after the comma, which is then still the first byte of the content, or after the opening bracket
 * At least 40 bytes are available */
#ifdef TFSJSON_AVX2
TFSJSON_GENERIC
#endif
static int tfsjson_next_short(tfsjson_parser* priv, tfsjson_string* n, const char* p) {
    unsigned c = (unsigned char)*p, type;
    if (c <= ' ') {
        p = tfsjson_short_spaces(priv, p);
        c = (unsigned char)*p;
        if (c <= ' ') {
            return tfsjson_next_generic(priv, n);
        }
    }
    if (priv->types & 1) {
        *(const char* volatile*)&n->buf = NULL;
        n->len = 0;
    }
    else {
        unsigned short end;
        size_t len;
        if (c != '"') {
            return (c | 0x20) == '}' && *priv->buf != ',' ? tfsjson_close(priv, n, p) : tfsjson_next_generic(priv, n);
        }
        *(const char* volatile*)&n->buf = ++p;
        while (!TFSJSON_LIKELY(tfsjson_short_string(p, &len, 1))) {
            p += 16;
            if (tfsjson_end(priv) - p < 20) {
                return tfsjson_next_generic(priv, n);
            }
        }
        p += len;
        n->len = (size_t)(p - n->buf);
        memcpy(&end, p, 2);
        if (end != ('"' | ':' << 8)) {
            if (end != ('"' | ' ' << 8) || p[2] != ':') {
                return tfsjson_next_generic(priv, n);
            }
            p++;
        }
        p += 2;
        c = (unsigned char)*p;
        if (c == ' ') {
            p++;
            c = (unsigned char)*p;
        }
    }
    type = tfsjson_type_from_char((char)c);
    if (type == TFSJSON_NONE) {
        return (c | 0x20) == '}' && !n->buf && *priv->buf != ',' ? tfsjson_close(priv, n, p) : tfsjson_next_generic(priv, n);
    }
    n->flags = type << TFSJSON_TYPE_OFFSET;
    tfsjson_move(priv, p);
    priv->flags = TFSJSON_FLAG_IS_PENDING;
#ifdef TFSJSON_AVX2
    priv->known = priv->known == 1; /* Same as the previous one in an array */
#endif
    return 0;
}
#endif

#ifdef TFSJSON_AVX2
/* Quote or backslash, whitespace: the table gives the byte itself if its 4 low bits are the ones of such character */
#define TFSJSON_QUOTE_TABLE \
    _mm256_setr_epi8(-1,-1,'"',-1,-1,-1,-1,-1,-1,-1,-1,-1,'\\',-1,-1,-1, -1,-1,'"',-1,-1,-1,-1,-1,-1,-1,-1,-1,'\\',-1,-1,-1)
#define TFSJSON_SPACE_TABLE \
    _mm256_setr_epi8(' ',-1,-1,-1,-1,-1,-1,-1,-1,'\t','\n',-1,-1,'\r',-1,-1, ' ',-1,-1,-1,-1,-1,-1,-1,-1,'\t','\n',-1,-1,'\r',-1,-1)

static int tfsjson_next_avx2(tfsjson_parser* priv, tfsjson_string* n, const char* p);

/* Return p. It is usually already known by the previous call, and the processor predicts that, so what follows does not wait for the end of the
 * calls done since. The address is read again (volatile), else the compiler would use p */
static TFSJSON_INLINE const char* tfsjson_position(const tfsjson_parser* priv, const char* p) {
    const tfsjson_uint64 after = *(const volatile tfsjson_uint64*)&priv->after;
    if (TFSJSON_LIKELY(priv->after == (tfsjson_uint64)p)) {
        p = (const char*)after;
        TFSJSON_KEEP_JUMP(p);
    }
    return p;
}

/* Long indentation: this function is only for keeping the usual path of tfsjson_next_avx2() as short as possible */
static TFSJSON_GENERIC int tfsjson_next_indented(tfsjson_parser* priv, tfsjson_string* n, const char* p) {
    return tfsjson_next_avx2(priv, n, p + 32);
}

/* Member of an object, p is after the comma or after the opening bracket. One load of 64 bytes for finding the name and the end of a short string:
 * this is faster than several searches because each one must wait for the position found by the previous one */
TFSJSON_AVX2 static int tfsjson_next_avx2(tfsjson_parser* priv, tfsjson_string* n, const char* previous) {
    const char* p = tfsjson_position(priv, previous);
    const __m256i quote_table = TFSJSON_QUOTE_TABLE;
    const __m256i space_table = TFSJSON_SPACE_TABLE;
    const __m256i x = TFSJSON_LOAD_32(p), y = TFSJSON_LOAD_32(p + 32);
    const tfsjson_uint64 first = TFSJSON_FIND_32(x, _mm256_shuffle_epi8(quote_table, x));
    tfsjson_uint64 quotes = first | (tfsjson_uint64)TFSJSON_FIND_32(y, _mm256_shuffle_epi8(quote_table, y)) << 32;
    const tfsjson_uint64 start = _tzcnt_u64(~(tfsjson_uint64)TFSJSON_FIND_32(x, _mm256_shuffle_epi8(space_table, x)));
    tfsjson_uint64 stop = first & (first - 1);
    if (TFSJSON_LIKELY(p[start] == '"' && (stop || (stop = quotes & (quotes - 1)) != 0))) {
        const char* const name = p + start + 1;
        unsigned short end;
        unsigned type;
        stop = _tzcnt_u64(stop);
        p += stop;
        quotes = quotes >> stop >> 2;
        memcpy(&end, p, 2);
        *(const char* volatile*)&n->buf = name;
        n->len = (size_t)(p - name);
        if (!TFSJSON_LIKELY(end == ('"' | ':' << 8))) {
            if (end != ('"' | ' ' << 8) || p[2] != ':') {
                return tfsjson_next_generic(priv, n);
            }
            p++;
            quotes >>= 1;
        }
        p += 2;
        if (*p == ' ') {
            TFSJSON_KEEP_JUMP(p);
            p++;
            quotes >>= 1;
        }
        type = tfsjson_type_from_char(*p);
        if (type == TFSJSON_NONE) {
            return tfsjson_next_generic(priv, n);
        }
        n->flags = type << TFSJSON_TYPE_OFFSET;
        tfsjson_move(priv, p);
        priv->flags = TFSJSON_FLAG_IS_PENDING;
        priv->known = quotes;
        if (quotes & 1) {
            priv->after = (tfsjson_uint64)p + _tzcnt_u64(quotes ^ 1) + 2; /* After the closing quote and the comma */
        }
        else {
            priv->after = (tfsjson_uint64)p + _tzcnt_u64(quotes) - start; /* Before the next name */
        }
        return 0;
    }
    if (start == 32 && p - priv->buf < 32 && priv->len >= 33 + TFSJSON_NEXT_MIN) {
        return tfsjson_next_indented(priv, n, p); /* Only once, so the recursion is limited */
    }
    return tfsjson_next_short(priv, n, p); /* Long name or very long indentation, or end of the level */
}

/* Same with an item of an array, if the last string of an array is not short */
TFSJSON_AVX2 static int tfsjson_next_string_avx2(tfsjson_parser* priv, tfsjson_string* n, const char* previous) {
    const char* const p = tfsjson_position(priv, previous);
    const __m256i quote_table = TFSJSON_QUOTE_TABLE;
    const __m256i space_table = TFSJSON_SPACE_TABLE;
    const __m256i x = TFSJSON_LOAD_32(p), y = TFSJSON_LOAD_32(p + 32);
    const tfsjson_uint64 quotes = TFSJSON_FIND_32(x, _mm256_shuffle_epi8(quote_table, x)) | (tfsjson_uint64)TFSJSON_FIND_32(y, _mm256_shuffle_epi8(quote_table, y)) << 32;
    const tfsjson_uint64 start = _tzcnt_u64(~(tfsjson_uint64)TFSJSON_FIND_32(x, _mm256_shuffle_epi8(space_table, x)));
    if (!TFSJSON_LIKELY(p[start] == '"')) {
        priv->strings = 0;
        return tfsjson_next_short(priv, n, p);
    }
    *(const char* volatile*)&n->buf = NULL;
    n->len = 0;
    n->flags = (unsigned)TFSJSON_STRING << TFSJSON_TYPE_OFFSET;
    tfsjson_move(priv, p + start);
    priv->flags = TFSJSON_FLAG_IS_PENDING;
    priv->known = quotes >> start;
    priv->after = (tfsjson_uint64)p + start + _tzcnt_u64(quotes >> start ^ 1) + 2;
    return 0;
}
#endif

int tfsjson_next(tfsjson_parser* priv, tfsjson_string* n) {
#ifdef TFSJSON_WORD
    /* Most usual case: the previous element is consumed */
    const char* p = priv->buf;
    if (TFSJSON_LIKELY(priv->len >= TFSJSON_NEXT_MIN)) {
        if (TFSJSON_LIKELY(priv->flags == TFSJSON_FLAG_NEED_COMMA)) {
            if (!TFSJSON_LIKELY(*p == ',')) {
                goto level_end;
            }
            p++;
        }
        else if (priv->flags) {
            return tfsjson_next_generic(priv, n);
        }
#ifdef TFSJSON_AVX2
        if (TFSJSON_LIKELY(!(priv->types & 1))) {
            if (TFSJSON_LIKELY(tfsjson_has_avx2())) {
                return tfsjson_next_avx2(priv, n, p);
            }
        }
        else if (priv->strings) {
            return tfsjson_next_string_avx2(priv, n, p);
        }
#endif
        return tfsjson_next_short(priv, n, p);
    }

    /* Same for the last bytes */
    if (priv->flags == TFSJSON_FLAG_NEED_COMMA && priv->len) {
        if (*p != ',') {
            goto level_end;
        }
        p++;
    }
    else if (priv->flags) {
        return tfsjson_next_generic(priv, n);
    }
#ifdef TFSJSON_AVX2
    if (priv->len >= 40) {
        return tfsjson_next_short(priv, n, p);
    }
#endif
    return tfsjson_next_generic(priv, n);

level_end:
    return tfsjson_next_end(priv, n);
#else
    return tfsjson_next_generic(priv, n);
#endif
}

static TFSJSON_GENERIC int tfsjson_value_generic(tfsjson_parser* priv, tfsjson_string* v) {
    const char* const begin = priv->buf;
    const char* const end = tfsjson_end(priv);
    const char* p = begin;
    const char* checked = tfsjson_resumed(priv) ? begin + (size_t)priv->known : NULL;
    unsigned type, flags = (priv->flags & TFSJSON_RESUME_ENCODED) ? TFSJSON_FLAG_MUST_BE_DECODED : 0;

    /* Previous element must not be consumed, even partially */
    if (!(priv->flags & TFSJSON_FLAG_IS_PENDING) || (priv->flags & TFSJSON_IS_SKIPPING)) {
        return -1;
    }

    type = tfsjson_type_from_char(*p);
    switch (type) {
        case TFSJSON_OBJECT:
        case TFSJSON_ARRAY: {
            return -1; /* It must be entered, or skipped by the next call */
        }
        case TFSJSON_STRING: {
            p = checked ? checked : begin + 1;
            if (!tfsjson_string_end(&p, end, &flags)) {
                return tfsjson_suspend(priv, tfsjson_resume_value, p, 0, flags);
            }
            *(const char* volatile*)&v->buf = begin + 1;
            v->len = (size_t)(p - begin) - 1;
            p++;
            break;
        }
        case TFSJSON_BOOLEAN:
        case TFSJSON_NULL: {
            const char* expected = *p == 't' ? "true" : *p == 'f' ? "false" : "null";
            for (; *expected; expected++, p++) {
                if (p == end) {
                    return 1;
                }
                if (*p != *expected) {
                    return -1;
                }
            }
            *(const char* volatile*)&v->buf = begin;
            v->len = (size_t)(p - begin);
            break;
        }
        default: { /* Number, maybe resumed after its start */
            const char* simple = NULL;
            const char* dot = NULL;
            if (checked) {
                p = checked;
            }
            else {
                /* Most of numbers: digits (or a sign first), and at most one decimal separator */
                for (p++; p < end && ((unsigned)(unsigned char)*p - '0' <= 9 || (*p == '.' && !dot)); p++) {
                    if (*p == '.') {
                        dot = p;
                    }
                }
                simple = p;
            }
            while (p < end && ((*p >= '0' && *p <= '9') || *p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E')) {
                p++;
            }
            if (p == end && !(priv->depth & TFSJSON_FINISHED)) {
                return tfsjson_suspend(priv, tfsjson_resume_value, p, 0, 0); /* The number may continue */
            }
            *(const char* volatile*)&v->buf = begin;
            v->len = (size_t)(p - begin);
            if (p == simple && v->len <= 16 && type == TFSJSON_NUMBER) {
                flags = (1 + (dot ? (unsigned)(p - dot) : 0)) * TFSJSON_LAYOUT_ONE;
            }
        }
    }

    v->flags = flags | type << TFSJSON_TYPE_OFFSET;
    tfsjson_move(priv, p);
    priv->flags = (priv->flags & TFSJSON_FLAG_NO_TYPE) | TFSJSON_FLAG_NEED_COMMA;
    return 0;
}

#ifdef TFSJSON_AVX2
/* String which is not short, at least 65 bytes are available. No branch on the escape sequences because they can not be predicted */
TFSJSON_AVX2 static int tfsjson_value_avx2(tfsjson_parser* priv, tfsjson_string* v) {
    const char* p = priv->buf + 1;
    const char* const end = tfsjson_end(priv);
    const __m256i quote = _mm256_set1_epi8('"'), backslash = _mm256_set1_epi8('\\');
    tfsjson_uint64 escaped = 0, all = 0;
    do {
        const __m256i x = TFSJSON_LOAD_32(p), y = TFSJSON_LOAD_32(p + 32);
        const tfsjson_uint64 backslashes = TFSJSON_FIND_32(x, backslash) | (tfsjson_uint64)TFSJSON_FIND_32(y, backslash) << 32;
        tfsjson_uint64 quotes = TFSJSON_FIND_32(x, quote) | (tfsjson_uint64)TFSJSON_FIND_32(y, quote) << 32;
        quotes &= ~tfsjson_find_escaped(backslashes, &escaped);
        if (quotes) {
            all |= backslashes & (quotes ^ (quotes - 1));
            p += tfsjson_first_bit(quotes);
            *(const char* volatile*)&v->buf = priv->buf + 1;
            v->len = (size_t)(p - priv->buf) - 1;
            v->flags = (unsigned)TFSJSON_STRING << TFSJSON_TYPE_OFFSET | (all ? TFSJSON_FLAG_MUST_BE_DECODED : 0);
            if (priv->types & 1) {
                priv->strings = v->len < 62; /* Else its end would not be found with its start */
            }
            tfsjson_move(priv, p + 1);
            priv->flags = TFSJSON_FLAG_NEED_COMMA;
            return 0;
        }
        all |= backslashes;
        p += 64;
    } while (end - p >= 64);
    tfsjson_suspend(priv, tfsjson_resume_value, p - escaped, 0, all ? TFSJSON_FLAG_MUST_BE_DECODED : 0); /* Resumed now */
    return tfsjson_value_generic(priv, v);
}
#endif

#if defined(TFSJSON_WORD) && !defined(TFSJSON_AVX2)
/* String which is not short */
static TFSJSON_GENERIC int tfsjson_value_long(tfsjson_parser* priv, tfsjson_string* v) {
    const char* p = priv->buf + 1;
    const char* const end = tfsjson_end(priv);
    unsigned flags = 0;
#ifdef TFSJSON_BLOCK_16
    tfsjson_uint64 escaped = 0;
    for (; end - p >= 64; p += 64) {
        tfsjson_block x[4];
        TFSJSON_LOAD_4(x, p, 16, 32, 48);
        if (!TFSJSON_MASK(TFSJSON_OR(TFSJSON_SAME_4(x, '"'), TFSJSON_SAME_4(x, '\\')))) {
            escaped = 0;
        }
        else {
            const tfsjson_uint64 backslashes = tfsjson_find_in_64(x, '\\');
            const tfsjson_uint64 quotes = tfsjson_find_in_64(x, '"') & ~tfsjson_find_escaped(backslashes, &escaped);
            if (backslashes & (quotes ^ (quotes - 1))) {
                flags = TFSJSON_FLAG_MUST_BE_DECODED;
            }
            if (quotes) {
                p += tfsjson_first_bit(quotes);
                goto end_found;
            }
        }
    }
    p -= escaped;
#endif
    if (!tfsjson_string_end(&p, end, &flags)) {
        return tfsjson_suspend(priv, tfsjson_resume_value, p, 0, flags);
    }
#ifdef TFSJSON_BLOCK_16
end_found:
#endif
    *(const char* volatile*)&v->buf = priv->buf + 1;
    v->len = (size_t)(p - priv->buf) - 1;
    v->flags = (unsigned)TFSJSON_STRING << TFSJSON_TYPE_OFFSET | flags;
    tfsjson_move(priv, p + 1);
    priv->flags = TFSJSON_FLAG_NEED_COMMA;
    return 0;
}
#endif

int tfsjson_value(tfsjson_parser* priv, tfsjson_string* v) {
#ifdef TFSJSON_WORD
    /* Most usual cases: string, short number, boolean or null */
    if (TFSJSON_LIKELY(priv->flags == TFSJSON_FLAG_IS_PENDING && priv->len > 16)) {
        const char* p = priv->buf;
        const unsigned c = (unsigned char)*p;
        unsigned flags;
        size_t len;
        if (c == '"') {
#ifdef TFSJSON_AVX2
            /* Its end is maybe already known */
            const tfsjson_uint64 quotes = priv->known & (priv->known - 1);
            if (TFSJSON_LIKELY(quotes)) {
                len = tfsjson_first_bit(quotes) - 1;
            }
            else if (priv->known || !tfsjson_short_string(p + 1, &len, 0)) {
                goto not_short;
            }
#else
            if (!TFSJSON_LIKELY(tfsjson_short_string(p + 1, &len, 0))) {
                return tfsjson_value_long(priv, v);
            }
#endif
            if (TFSJSON_LIKELY(p[len + 1] == '"')) {
                *(const char* volatile*)&v->buf = p + 1;
                v->len = len;
                v->flags = (unsigned)TFSJSON_STRING << TFSJSON_TYPE_OFFSET;
                priv->buf = p + len + 2;
                priv->len -= len + 2;
                priv->flags = TFSJSON_FLAG_NEED_COMMA;
                return 0;
            }
#ifdef TFSJSON_AVX2
        not_short:
            if (priv->len > 64 && tfsjson_has_avx2()) {
                priv->known = 1;
                return tfsjson_value_avx2(priv, v);
            }
            return tfsjson_value_generic(priv, v);
#else
            return tfsjson_value_long(priv, v);
#endif
        }
        if (TFSJSON_LIKELY(c <= '9')) {
            /* Number, the first character is a digit or the sign (it is checked by tfsjson_next) */
#ifdef TFSJSON_BLOCK_16
            unsigned next;
            flags = (unsigned)TFSJSON_NUMBER << TFSJSON_TYPE_OFFSET | TFSJSON_LAYOUT_ONE;
#ifdef TFSJSON_NEON
            if (TFSJSON_LIKELY(tfsjson_short_number(p + 1, &len, &flags))) {
                next = (unsigned char)p[len + 1];
            }
            else
#endif
            {
                tfsjson_mask others = tfsjson_find_not_digit(p + 1);
                if (!TFSJSON_LIKELY(others)) {
                    if (priv->len <= 33 || !(others = tfsjson_find_not_digit(p + 17))) {
                        return tfsjson_value_generic(priv, v);
                    }
                    len = TFSJSON_FIRST(others) + 16;
                    next = (unsigned char)p[len + 1];
                    goto number_end;
                }
                len = TFSJSON_FIRST(others); /* Digits after the first character */
                next = (unsigned char)p[len + 1];
                if (next == '.') {
                    const size_t dot = len;
                    others &= others - 1;
                    if (TFSJSON_LIKELY(others)) {
                        len = TFSJSON_FIRST(others);
                    }
                    else {
                        if (priv->len <= 33 || !(others = tfsjson_find_not_digit(p + 17))) {
                            return tfsjson_value_generic(priv, v);
                        }
                        len = TFSJSON_FIRST(others) + 16;
                    }
                    flags += (unsigned)(len - dot) * TFSJSON_LAYOUT_ONE;
                    next = (unsigned char)p[len + 1];
                }
            }
        number_end:
            if (tfsjson_is_exponent(next)) {
                return tfsjson_value_generic(priv, v);
            }
#else
            return tfsjson_value_generic(priv, v);
#endif
        }
        else {
            /* "false", "null" or "true" without branch on the first letter, which can not be predicted. The last one is not possible: "{" or "[" */
            static const char texts[4][5] = { "alse", "null", "true", "" };
            static const unsigned char types[4] = { TFSJSON_BOOLEAN << TFSJSON_TYPE_OFFSET, TFSJSON_NULL << TFSJSON_TYPE_OFFSET, TFSJSON_BOOLEAN << TFSJSON_TYPE_OFFSET, 0 };
            const size_t i = c >> 3 & 3, is_false = !i;
            unsigned x, y;
            memcpy(&x, p + is_false, 4);
            memcpy(&y, texts[i], 4);
            if (!TFSJSON_LIKELY(x == y)) {
                return tfsjson_value_generic(priv, v);
            }
            len = 3 + is_false;
            flags = types[i];
        }
        *(const char* volatile*)&v->buf = p;
        v->len = len + 1;
        v->flags = flags;
        priv->buf = p + len + 1;
        priv->len -= len + 1;
        priv->flags = TFSJSON_FLAG_NEED_COMMA;
        return 0;
    }
#endif
    return tfsjson_value_generic(priv, v);
}

int tfsjson_enter(tfsjson_parser* priv) {
    const unsigned types = priv->types;
    unsigned c;

    /* Previous element must not be consumed, even partially */
    if ((priv->flags & ~TFSJSON_FLAG_NO_TYPE) != TFSJSON_FLAG_IS_PENDING
        || ((c = (unsigned char)*priv->buf) | 0x20) != '{' /* 0x20: also "[" */
        || priv->depth >= TFSJSON_DEPTH_MAX) {
        return -1;
    }

    /* The lowest bit is set for "[". The oldest type is forgotten if there are too many ones */
    priv->types = (types & TFSJSON_TYPES_LAST) | ((types * 2 + ('{' >> 5) - (c >> 5)) & (TFSJSON_TYPES_LAST * 2 - 1));
    priv->flags = 0;
    priv->depth += TFSJSON_DEPTH_ONE;
    tfsjson_next_char(priv);
    return 0;
}

int tfsjson_leave(tfsjson_parser* priv) {
    int result;

    if (priv->depth < TFSJSON_DEPTH_ONE) {
        return -1; /* No entered element */
    }

    /* Start, else resuming. The value of an announced element is part of the content to skip */
    priv->flags &= ~TFSJSON_RESUME_MASK;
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

tfsjson_type_t (tfsjson_type)(const tfsjson_string* v) {
    return tfsjson_type(v);
}

/* Decode "\uXXXX", return -1 if it is not such sequence */
static long tfsjson_decode_u(const char* buf, size_t len) {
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

/* Characters escaped by a letter (the letter is the index), a table avoids branches which can not be predicted */
static const char tfsjson_escapes[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '"', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '/', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '\\', 0, 0, 0,
    0, 0, '\b', 0, 0, 0, '\f', 0, 0, 0, 0, 0, 0, 0, '\n', 0, 0, 0, '\r', 0, '\t', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

/* Decode the escape sequence at buf (len is at least 2) in utf8, return its decoded length. An invalid one is kept as is */
static TFSJSON_GENERIC unsigned tfsjson_decode_escape(const char* buf, size_t len, char* utf8, unsigned* escape_len) {
    long value;
    unsigned i, count;
    *escape_len = 2;
    utf8[0] = tfsjson_escapes[(unsigned char)buf[1]];
    if (utf8[0]) {
        return 1;
    }
    value = tfsjson_decode_u(buf, len);
    if (value < 0) {
        utf8[0] = buf[0];
        utf8[1] = buf[1];
        return 2;
    }
    *escape_len = 6;
    if (value >= 0xD800 && value < 0xE000) {
        /* Surrogates */
        const long low = value < 0xDC00 ? tfsjson_decode_u(buf + 6, len - 6) : -1;
        if (low >= 0xDC00 && low < 0xE000) {
            value = 0x10000 + ((value - 0xD800) << 10) + (low - 0xDC00);
            *escape_len = 12;
        }
        else {
            value = 0xFFFD;
        }
    }

    /* UTF-8 */
    if (value < 0x80) {
        utf8[0] = (char)value;
        return 1;
    }
    count = 2U + (value >= 0x800) + (value >= 0x10000);
    for (i = count - 1; i; i--) {
        utf8[i] = (char)(0x80 | (value & 0x3F));
        value >>= 6;
    }
    utf8[0] = (char)(0xF00 >> count | value);
    return count;
}

/* The length for func is an unsigned, so a long content is provided in several blocks */
static void tfsjson_provide(void* s, const char* buf, size_t len, void (*func)(void*, const char*, unsigned)) {
    const unsigned max = 1U << 30;
    for (; len > max; buf += max, len -= max) {
        func(s, buf, max);
    }
    func(s, buf, (unsigned)len);
}

void tfsjson_decode(void* s, const tfsjson_string* v, void (*func)(void*, const char*, unsigned)) {
    const char* buf = v->buf;
    const char* buf_begin = buf;
    size_t len = (size_t)v->len;

    if (!len) {
        return;
    }

    if (!(v->flags & TFSJSON_FLAG_MUST_BE_DECODED)) {
        tfsjson_provide(s, buf, len, func);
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
        if (buf != buf_begin) {
            tfsjson_provide(s, buf_begin, (size_t)(buf - buf_begin), func);
        }
        func(s, utf8, utf8_len);
        buf += escape_len;
        buf_begin = buf;
        len -= escape_len;
    }
    if (buf != buf_begin) {
        tfsjson_provide(s, buf_begin, (size_t)(buf - buf_begin), func);
    }
}

static void tfsjson_copy(char* out, const char* in, size_t len) {
#ifdef TFSJSON_WORD
    /* Most of contents are short: memcpy() with a constant size is not a call, and the blocks overlap each other for having few branches on the length */
#ifdef TFSJSON_BLOCK_16
    if (len >= 16 && len <= 64) {
        const size_t c = len - 16, b = c < 32 ? c : 32, a = c < 16 ? c : 16;
        tfsjson_block x[4];
        TFSJSON_LOAD_4(x, in, a, b, c);
        TFSJSON_STORE_4(out, x, a, b, c);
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

struct tfsjson_buffer {
    char*          buf;
    tfsjson_uint64 size;
    size_t         len;
};

static void tfsjson_buffer_append(void* s, const char* buf, unsigned len) {
    struct tfsjson_buffer* b = (struct tfsjson_buffer*)s;
    if (b->len < b->size) {
        tfsjson_copy(b->buf + b->len, buf, (size_t)(len < b->size - b->len ? len : b->size - b->len));
    }
    b->len += len;
}

#ifdef TFSJSON_WORD
/* Decode an escape sequence (at least 2 bytes) without call if it is a usual one, return its length */
static TFSJSON_INLINE unsigned tfsjson_decode_usual(const char* p, const char* end, char** out) {
    unsigned escape_len;
    **out = tfsjson_escapes[(unsigned char)p[1]];
    if (TFSJSON_LIKELY(**out)) {
        ++*out;
        return 2;
    }
    *out += tfsjson_decode_escape(p, (size_t)(end - p), *out, &escape_len);
    return escape_len;
}

/* Decode in a buffer having at least len + 1 bytes (the decoded content is never longer), copy and search are done at the same time
 * Used for short contents, and for all of them if there is nothing better */
static size_t tfsjson_decode_direct(char* out, const char* p, size_t len) {
    const char* const out_begin = out;
    const char* const end = p + len;
    for (;;) {
#if !defined(TFSJSON_BLOCK_16) || defined(TFSJSON_AVX2) /* Else there are less than 16 bytes */
        while (end - p >= TFSJSON_BLOCK_SIZE) {
            tfsjson_block x;
            tfsjson_mask found;
            TFSJSON_LOAD(x, p);
            TFSJSON_STORE(out, x);
            found = TFSJSON_FIND(x, '\\');
            if (found) {
                p += TFSJSON_FIRST(found);
                out += TFSJSON_FIRST(found);
                break;
            }
            p += sizeof(x);
            out += sizeof(x);
        }
#endif
        while (p < end && *p != '\\') {
            *out++ = *p++;
        }
        if (end - p < 2) {
            break;
        }
        p += tfsjson_decode_usual(p, end, &out);
    }
    if (p != end) {
        *out++ = '\\';
    }
    *out = '\0';
    return (size_t)(out - out_begin);
}
#endif

#ifdef TFSJSON_BLOCK_16
#ifdef TFSJSON_AVX2
#define TFSJSON_STORE_32(p, x) _mm256_storeu_si256((__m256i*)(void*)(p), x)
#define TFSJSON_LOAD_64(x, p)  ((x)[0] = TFSJSON_LOAD_32(p), (x)[1] = TFSJSON_LOAD_32((p) + 32))
#define TFSJSON_STORE_64(p, x) (TFSJSON_STORE_32(p, (x)[0]), TFSJSON_STORE_32((p) + 32, (x)[1]))
#define TFSJSON_FIND_ALL(x)    (TFSJSON_FIND_32((x)[0], backslash) | (tfsjson_uint64)TFSJSON_FIND_32((x)[1], backslash) << 32)
#define TFSJSON_FIND_64(x)     TFSJSON_FIND_ALL(x)
#else
#define TFSJSON_LOAD_64(x, p)  TFSJSON_LOAD_4(x, p, 16, 32, 48)
#define TFSJSON_STORE_64(p, x) TFSJSON_STORE_4(p, x, 16, 32, 48)
#define TFSJSON_FIND_ALL(x)    tfsjson_find_in_64(x, '\\')
#define TFSJSON_FIND_64(x)     (TFSJSON_MASK(TFSJSON_SAME_4(x, '\\')) ? TFSJSON_FIND_ALL(x) : 0) /* Faster if there is nothing */
#endif
/* Same with 64 bytes at once, len is at least 16
 *
 * The place of the escape sequences and the length can not be predicted, so there are few branches: 64 bytes are always copied. For that, the last bytes are
 * read from a copy of them followed by zeros (tail), and written in another place if there is no room after the decoded content (has_room is 0). Same for the
 * search: what is found in the last bytes is known before, with the end of the content, and what is found is kept for the next escape sequence */
#ifdef TFSJSON_AVX2
TFSJSON_AVX2
#endif
static size_t tfsjson_decode_blocks(char* out, const char* p, size_t len, int has_room) {
    const char* const out_begin = out;
    const char* const end = p + len;
    char tail[128], small[128];
    char* const tail_end = tail + (len < 64 ? len : 64);
    char* real_out = NULL;
    tfsjson_uint64 found = 0, last; /* A bit per byte, from p for found, in the last bytes for last */
    unsigned last_len, count;       /* last_len is 63 at most because there is also a bit for the end */
#ifdef TFSJSON_AVX2
    const __m256i backslash = _mm256_set1_epi8('\\');
    __m256i x[2];
#else
    tfsjson_block x[4];
#endif
    memset(tail_end, 0, 64);
    if (len >= 64) {
        TFSJSON_LOAD_64(x, end - 64);
        TFSJSON_STORE_64(tail, x);
        last = TFSJSON_FIND_ALL(x) >> 1;
        last_len = 63;
        while (end - p >= 64) {
            TFSJSON_LOAD_64(x, p);
            TFSJSON_STORE_64(out, x);
            if (!found) {
                found = TFSJSON_FIND_64(x);
                if (!found) {
                    p += 64;
                    out += 64;
                    continue;
                }
            }
            count = (unsigned)tfsjson_first_bit(found);
            found >>= count;
            p += count;
            out += count;
            if (end - p < 2) {
                break;
            }
            count = tfsjson_decode_usual(p, end, &out);
            p += count;
            found >>= count;
        }
    }
    else {
        /* The blocks overlap each other */
        const unsigned c = (unsigned)len - 16, b = c < 32 ? c : 32, a = c < 16 ? c : 16;
        tfsjson_block y[4];
        last_len = (unsigned)len;
        TFSJSON_LOAD_4(y, p, a, b, c);
        TFSJSON_STORE_4(tail, y, a, b, c);
#ifdef TFSJSON_NEON
        last = tfsjson_find_in_64(y, '\\');
        last = (last & 0xFFFF) | (last >> 16 & 0xFFFF) << a | (last >> 32 & 0xFFFF) << b | last >> 48 << c;
#else
        last = TFSJSON_FIND(y[0], '\\') | (tfsjson_uint64)TFSJSON_FIND(y[1], '\\') << a | (tfsjson_uint64)TFSJSON_FIND(y[2], '\\') << b | (tfsjson_uint64)TFSJSON_FIND(y[3], '\\') << c;
#endif
    }

    /* The last bytes */
    count = (unsigned)(end - p);
    found = last >> (last_len - count) | (tfsjson_uint64)1 << count;
    p = tail_end - count;
    if (!has_room) {
        real_out = out;
        out = small;
    }
    for (;;) {
        TFSJSON_LOAD_64(x, p);
        TFSJSON_STORE_64(out, x);
        count = (unsigned)tfsjson_first_bit(found);
        found >>= count;
        p += count;
        out += count;
        if (tail_end - p < 2) {
            out += tail_end - p; /* A backslash, it is already copied */
            break;
        }
        count = tfsjson_decode_usual(p, tail_end, &out);
        p += count;
        found >>= count;
    }
    if (real_out) {
        count = (unsigned)(out - small);
        tfsjson_copy(real_out, small, count);
        out = real_out + count;
    }
    *out = '\0';
    return (size_t)(out - out_begin);
}
#endif

tfsjson_uint64 tfsjson_decode_buffer(char* buf, tfsjson_uint64 size, const tfsjson_string* v) {
    struct tfsjson_buffer b;
#ifdef TFSJSON_WORD
    if ((v->flags & TFSJSON_FLAG_MUST_BE_DECODED) && size > v->len) {
#ifdef TFSJSON_BLOCK_16
        if (v->len >= 16
#ifdef TFSJSON_AVX2
            && tfsjson_has_avx2()
#endif
            ) {
            return tfsjson_decode_blocks(buf, v->buf, (size_t)v->len, size - v->len >= 64);
        }
#endif
        return tfsjson_decode_direct(buf, v->buf, (size_t)v->len);
    }
#endif
    b.buf = buf;
    b.size = size;
    b.len = 0;
    if (!(v->flags & TFSJSON_FLAG_MUST_BE_DECODED)) {
        tfsjson_provide(&b, v->buf, (size_t)v->len, tfsjson_buffer_append);
    }
    else if (v->len) {
        tfsjson_decode(&b, v, tfsjson_buffer_append);
    }
    if (size) {
        buf[(size_t)(b.len < size ? b.len : size - 1)] = '\0';
    }
    return b.len;
}

/* Comparison of decoded content, s points to what remains to compare, NULL if different */
static void tfsjson_compare_append(void* s, const char* buf, unsigned len) {
    const char** expected = (const char**)s;
    for (; len && *expected; buf++, len--) {
        *expected = **expected && *buf == **expected ? *expected + 1 : NULL;
    }
}

int tfsjson_equal(tfsjson_string a, const char* b) {
    size_t i;
    if (!a.buf) {
        return 0;
    }
    if (a.flags & TFSJSON_FLAG_MUST_BE_DECODED) {
        tfsjson_decode(&b, &a, tfsjson_compare_append);
        return b && !*b;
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

/* Decoded content of a number or a boolean, without its surrounding whitespaces */
struct tfsjson_number {
    char     buf[64];
    unsigned len;       /* More than the size of buf if the content is not a number: too long, or whitespaces inside */
    int      has_space; /* There are whitespaces after what is in buf */
};

static void tfsjson_number_append(void* s, const char* buf, unsigned len) {
    struct tfsjson_number* number = (struct tfsjson_number*)s;
    for (; len && number->len <= sizeof(number->buf); buf++, len--) {
        if (tfsjson_is_space(*buf)) {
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
static const char* tfsjson_number_text(const tfsjson_string* v, struct tfsjson_number* number, const char** end) {
    const char* p = v->buf;
    size_t len = (size_t)v->len;
    if (!p) {
        return NULL;
    }
    if (v->flags & TFSJSON_FLAG_MUST_BE_DECODED) {
        number->len = 0;
        number->has_space = 0;
        tfsjson_decode(number, v, tfsjson_number_append);
        *end = number->buf + number->len;
        return number->len <= sizeof(number->buf) ? number->buf : NULL;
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
static int tfsjson_get_integer(const tfsjson_string* v, tfsjson_uint64* value, int* negative) {
    struct tfsjson_number number;
    const char* end;
    const char* p = tfsjson_number_text(v, &number, &end);
    tfsjson_uint64 result = 0;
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
        if (digit > 9 || result > (~(tfsjson_uint64)0 - digit) / 10) {
            return -1;
        }
        result = result * 10 + digit;
    }
    *value = result;
    return 0;
}

int tfsjson_to_uint64(const tfsjson_string* v, tfsjson_uint64* result) {
    tfsjson_uint64 value;
    int negative;
    if (tfsjson_get_integer(v, &value, &negative) || (negative && value)) {
        return -1;
    }
    *result = value;
    return 0;
}

int tfsjson_to_int64(const tfsjson_string* v, tfsjson_int64* result) {
    const tfsjson_uint64 max = ~(tfsjson_uint64)0 >> 1;
    tfsjson_uint64 value;
    int negative;
    if (tfsjson_get_integer(v, &value, &negative) || value > max + (negative ? 1 : 0)) {
        return -1;
    }
    *result = negative && value ? -(tfsjson_int64)(value - 1) - 1 : (tfsjson_int64)value;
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
/* a * 10^8 + b, both have 8 digits from 0 to 9, the first one is the lowest byte */
static TFSJSON_INLINE tfsjson_uint64 tfsjson_16_digits(tfsjson_uint64 a, tfsjson_uint64 b) {
#ifdef TFSJSON_SSE2
    __m128i x = _mm_unpacklo_epi64(_mm_cvtsi64_si128((tfsjson_int64)a), _mm_cvtsi64_si128((tfsjson_int64)b));
    tfsjson_uint64 y;
    x = _mm_srli_epi16(_mm_mullo_epi16(x, _mm_set1_epi16(10 << 8 | 1)), 8); /* Values of 2 digits */
    x = _mm_madd_epi16(x, _mm_set1_epi32(1 << 16 | 100)); /* 4 digits */
    x = _mm_madd_epi16(_mm_packs_epi32(x, x), _mm_set1_epi32(1 << 16 | 10000)); /* 8 digits */
    y = (tfsjson_uint64)_mm_cvtsi128_si64(x);
    return (y & 0xFFFFFFFF) * 100000000 + (y >> 32);
#else
    const tfsjson_uint64 mask = (tfsjson_uint64)0xFF << 32 | 0xFF;
    const tfsjson_uint64 low = (tfsjson_uint64)1000000 << 32 | 100, high = (tfsjson_uint64)10000 << 32 | 1;
    a = a * 10 + (a >> 8); /* Values of 2 digits, 1 byte of 2 */
    b = b * 10 + (b >> 8);
    a = ((a & mask) * low + (a >> 16 & mask) * high) >> 32;
    b = ((b & mask) * low + (b >> 16 & mask) * high) >> 32;
    return a * 100000000 + b;
#endif
}
#endif
#endif

#if TFSJSON_EXACT_DOUBLE
/* mantissa / 10^n, n is at most 22. If the mantissa has more than 53 bits there are 2 roundings, so the result is corrected with the exact remainder.
 * It is computed modulo 2^64, this is enough because it is less than 2 * 5^22 for a result having an error of less than 2 units. Return 0 if not possible */
static int tfsjson_divide(tfsjson_uint64 mantissa, unsigned n, double* result) {
    const tfsjson_int64 divisor = (tfsjson_int64)(tfsjson_powers[n] / (double)((tfsjson_uint64)1 << n)); /* 5^n */
    union {
        double   value;
        tfsjson_uint64 bits;
    } x;
    tfsjson_uint64 value;
    tfsjson_int64 remainder;
    int shift;
    x.value = (double)mantissa / tfsjson_powers[n];
    *result = x.value;
    if (!(mantissa >> 53)) {
        return 1;
    }
    value = (x.bits & (((tfsjson_uint64)1 << 52) - 1)) | (tfsjson_uint64)1 << 52;
    shift = 1075 - (int)(x.bits >> 52) - (int)n; /* result is value / 2^(shift + n) */
    if (shift < 0) {
        return 0;
    }
    remainder = (tfsjson_int64)((shift < 64 ? mantissa << shift : 0) - value * (tfsjson_uint64)divisor);
    if (remainder < 0 && value == (tfsjson_uint64)1 << 52) {
        return 0; /* The unit is not the same under the result */
    }
    for (; 2 * remainder + (tfsjson_int64)(x.bits & 1) > divisor; remainder -= divisor) {
        x.bits++;
    }
    for (; 2 * remainder - (tfsjson_int64)(x.bits & 1) < -divisor; remainder += divisor) {
        x.bits--;
    }
    *result = x.value;
    return 1;
}
#endif

static TFSJSON_GENERIC int tfsjson_to_double_generic(const tfsjson_string* v, double* result) {
#if TFSJSON_EXACT_DOUBLE
    tfsjson_uint64 mantissa = 0;
#endif
    struct tfsjson_number number;
    const char* end;
    const char* p = tfsjson_number_text(v, &number, &end);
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
    else if (count <= 19 && exponent >= -22 && exponent <= 0 && tfsjson_divide(mantissa, (unsigned)-exponent, &value)) {
    }
    else if (count <= 19 && !(mantissa >> 53) && exponent > 0 && exponent <= 22) {
        value = (double)mantissa * tfsjson_powers[exponent];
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

#if TFSJSON_EXACT_DOUBLE
/* In the 3 next functions, tfsjson_value found only digits and at most one decimal separator, their count is in the flags (the decimal separator is checked,
 * in case of the caller changed the length). after is the count of digits after the decimal separator + 1, 0 if there is no separator */

/* At most 16 characters: the integer is an exact double, so there is only one rounding */
static int tfsjson_to_double_short(const tfsjson_string* v, double* result) {
    static const double signs[] = { 1, -1 };
    const char* p = v->buf;
    const char* const end = p + (size_t)v->len;
    const size_t negative = *p == '-', after = v->flags / TFSJSON_LAYOUT_ONE - 1;
    const char* const dot = end - after;
    tfsjson_uint64 mantissa = 0;
    p += negative;
    if (TFSJSON_LIKELY(p < dot)) {
        do {
            mantissa = mantissa * 10 + (unsigned char)*p - '0';
        } while (++p < dot);
        if (!after) {
            *result = (double)(tfsjson_int64)mantissa * signs[negative];
            return 0;
        }
        if (*p == '.') {
            while (++p < end) {
                mantissa = mantissa * 10 + (unsigned char)*p - '0';
            }
            *result = (double)(tfsjson_int64)mantissa / tfsjson_powers[after - 1] * signs[negative];
            return 0;
        }
    }
    return tfsjson_to_double_generic(v, result);
}

#ifdef TFSJSON_WORD
/* More than 16 characters: usually at most 8 digits before the decimal separator (a, the first one is in the lowest byte), 9 to 16 digits after it */
static TFSJSON_GENERIC int tfsjson_to_double_long(const tfsjson_string* v, double* result, tfsjson_uint64 a, size_t before, size_t after) {
    if (after >= 10 && before + after <= 20) {
        const char* const end = v->buf + (size_t)v->len;
        const unsigned shift = 136 - 8 * (unsigned)after;
        tfsjson_uint64 b, c;
        memcpy(&b, end - 16, 8);
        memcpy(&c, end - 8, 8);
        b = (b ^ TFSJSON_ALL('0')) >> shift << shift;
        a = tfsjson_16_digits(0, a) * (tfsjson_uint64)tfsjson_powers[after - 1] + tfsjson_16_digits(b, c ^ TFSJSON_ALL('0'));
        if (tfsjson_divide(a, (unsigned)after - 1, result)) {
            *result = *v->buf == '-' ? -*result : *result;
            return 0;
        }
    }
    return tfsjson_to_double_generic(v, result);
}

/* More than 8 characters: usually at most 8 digits on each side of the decimal separator */
static TFSJSON_GENERIC int tfsjson_to_double_medium(const tfsjson_string* v, double* result) {
    const char* p = v->buf;
    const size_t len = (size_t)v->len, negative = *p == '-', after = v->flags / TFSJSON_LAYOUT_ONE - 1;
    const size_t before = len - negative - after;
    if (before - 1 <= 7 && after - 2 <= 15 && p[negative + before] == '.') {
        tfsjson_uint64 a, b;
        memcpy(&a, p + negative, 8);
        a = (a ^ TFSJSON_ALL('0')) << (64 - 8 * before);
        if (len > 16) {
            return tfsjson_to_double_long(v, result, a, before, after);
        }
        if (after <= 9) {
            static const double divisors[] = { 1e8, -1e8 };
            memcpy(&b, p + len - 8, 8);
            b = (b ^ TFSJSON_ALL('0')) >> (72 - 8 * after);
            *result = (double)(tfsjson_int64)tfsjson_16_digits(a, b) / divisors[negative];
            return 0;
        }
    }
    if (!after && before - 9 <= 10) {
        /* Integer of 9 to 19 digits (identifier, timestamp...) */
        const char* const end = p + len;
        tfsjson_uint64 a, b, high = 0;
        for (p += negative; end - p > 16; p++) {
            high = high * 10 + (unsigned char)*p - '0';
        }
        memcpy(&a, p, 8);
        memcpy(&b, end - 8, 8);
        a = (a ^ TFSJSON_ALL('0')) << 8 * (16 - (end - p));
        a = high * 10000000000000000 + tfsjson_16_digits(a, b ^ TFSJSON_ALL('0'));
        if (!(a >> 63)) {
            *result = negative ? -(double)(tfsjson_int64)a : (double)(tfsjson_int64)a;
            return 0;
        }
    }
    return len > 16 ? tfsjson_to_double_generic(v, result) : tfsjson_to_double_short(v, result);
}
#endif
#endif

int tfsjson_to_double(const tfsjson_string* v, double* result) {
#if TFSJSON_EXACT_DOUBLE
    if (TFSJSON_LIKELY(v->flags >= TFSJSON_LAYOUT_ONE)) {
#ifdef TFSJSON_WORD
        if (TFSJSON_LIKELY(v->len <= 8)) {
            return tfsjson_to_double_short(v, result);
        }
        return tfsjson_to_double_medium(v, result);
#else
        if (v->len <= 16) {
            return tfsjson_to_double_short(v, result);
        }
#endif
    }
#endif
    return tfsjson_to_double_generic(v, result);
}

static TFSJSON_GENERIC int tfsjson_to_bool_generic(const tfsjson_string* v, int* result) {
    struct tfsjson_number number;
    const char* end;
    const char* p = tfsjson_number_text(v, &number, &end);
    tfsjson_string text;
    if (!p) {
        return -1;
    }
    text.buf = p;
    text.len = (size_t)(end - p);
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

int tfsjson_to_bool(const tfsjson_string* v, int* result) {
#ifdef TFSJSON_WORD
    /* Most usual cases: nothing around. No branch on the value, which can not be predicted */
    if (v->len - 4 <= 1) {
        const unsigned is_false = (unsigned)v->len - 4;
        unsigned x;
        memcpy(&x, v->buf + is_false, 4);
        if (x == 0x65757274U - is_false * (0x65757274U - 0x65736C61U) && *v->buf == 't' - (int)is_false * ('t' - 'f')) {
            *result = !is_false;
            return 0;
        }
    }
#endif
    return tfsjson_to_bool_generic(v, result);
}

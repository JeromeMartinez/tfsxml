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
 * Compatibility layer with the simdjson API, based on tfsjson
 *
 * The content is read by only one tfsjson_parser, in the memory of the parser
 * of the caller. Values, arrays, objects and iterators are only places in the
 * content: if the tfsjson_parser is at this place the value is read from there
 * (this is in the header, without call), else it moves to this place or, for
 * the functions which must not change the current place, another
 * tfsjson_parser is created.
 *
 * Strings: simdjson checks that the whole content is UTF-8 and has no control
 * character in the strings, and copies each string in its memory. Here this is
 * done only for the strings which are requested, and in a single pass for each
 * one: copy, decoding and checks.
 */

#include "tfsjson_simdjson.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <new>
#include <vector>

#if defined(__GNUC__)
    #define TFSJSON_SIMDJSON_COLD __attribute__((noinline, cold))
    #define TFSJSON_SIMDJSON_INLINE inline __attribute__((always_inline))
#elif defined(_MSC_VER)
    #define TFSJSON_SIMDJSON_COLD __declspec(noinline)
    #define TFSJSON_SIMDJSON_INLINE __forceinline
#else
    #define TFSJSON_SIMDJSON_COLD
    #define TFSJSON_SIMDJSON_INLINE inline
#endif

/* Strings are read by blocks of 32 bytes with AVX2 (this is checked at runtime, same conditions as in tfsjson.c) or of 16 bytes with NEON or WebAssembly
 * SIMD, else by words of 8 bytes */
#if defined(TFSJSON_SIMDJSON_SSE2) && !defined(TFSJSON_NO_AVX2)
    #if defined(__AVX2__) && ((defined(__BMI__) && defined(__BMI2__)) || (defined(_MSC_VER) && !defined(__clang__)))
        #define TFSJSON_SIMDJSON_TARGET
    #elif defined(__GNUC__) && ((defined(__clang__) && __clang_major__ >= 4) || (!defined(__clang__) && __GNUC__ >= 8))
        #define TFSJSON_SIMDJSON_TARGET __attribute__((target("avx2,bmi,bmi2")))
    #elif defined(_MSC_VER) && !defined(__clang__)
        #include <intrin.h>
        #define TFSJSON_SIMDJSON_TARGET
    #endif
    #ifdef TFSJSON_SIMDJSON_TARGET
        #include <immintrin.h>
        #define TFSJSON_SIMDJSON_AVX2
    #endif
#elif defined(TFSJSON_SIMDJSON_NEON) || defined(TFSJSON_SIMDJSON_SIMD128)
    #define TFSJSON_SIMDJSON_TARGET
#endif

namespace TFSJSON_SIMDJSON_NAMESPACE {

using namespace internal;
using ondemand::json_type;

/** -------------------------------------------------------------------------
        Errors
------------------------------------------------------------------------- **/

const char* error_message(error_code error) noexcept {
    static const char* const messages[] = {
        "No error",
        "The content is bigger than what the parser supports",
        "The memory can not be allocated",
        "The structure of the JSON content is not valid (missing comma or colon, wrong bracket...)",
        "Too many nested arrays and objects",
        "A string has an escape sequence which is not valid",
        "A value starting with t is not true",
        "A value starting with f is not false",
        "A value starting with n is not null",
        "A number is not valid",
        "An integer is out of the range of 64-bit integers",
        "The content is not valid UTF-8",
        "Not initialized",
        "No JSON content",
        "A string has a control character which is not escaped",
        "A string has no closing quote",
        "The processor is not supported",
        "The value has not the requested type",
        "The number is out of the range of the requested type",
        "The array has not enough elements",
        "The object has no such field",
        "The file can not be read",
        "The JSON Pointer or JSONPath is not valid",
        "The URI fragment is not valid",
        "Unexpected error",
        "The parser is already used for another document",
        "The value is not at the current place of the document",
        "Not enough padding after the content",
        "The document ends inside an array or object",
        "A document which is not an array or object can not be used as a value",
        "The current place is after the end of the document",
        "The document has something after its value",
        "The provided memory is not enough",
        "The object has an unknown field",
        "A comment has no end"
    };
    static_assert(sizeof(messages) / sizeof(*messages) == NUM_ERROR_CODES, "One message for each error");
    return error >= 0 && error < NUM_ERROR_CODES ? messages[error] : messages[UNEXPECTED_ERROR];
}

namespace internal {

const unsigned char characters[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 0, 0, 8, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    8, 0, 0x14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 3, 0, 0x20,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 8, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9, 0x30, 8, 0, 0,
    0, 0, 0x40, 0, 0, 0, 0x55, 0, 0, 0, 0, 0, 0, 0, 0x66, 0,
    0, 0, 0x70, 0, 0x85, 0, 0, 0, 0, 0, 0, 10, 0, 8, 0, 0
};
static const char escapes[] = "\0\"/\\\b\f\n\r\t";

/* tfsjson_parser::flags, same as in tfsjson.c */
enum {
    is_pending = 1,     /* The current place is the start of a value */
    need_comma = 2,     /* The current place is after a value */
    no_type    = 4,     /* It is not known if the current level is an array or an object */
    skip_one   = 16,
    skip_mask  = 0x7FFFFF0 /* Count of levels to skip */
};

enum { margin = 64 }; /* Bytes after the copies of the content: what is written by blocks after a string */

static TFSJSON_SIMDJSON_INLINE bool is_space(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }
static TFSJSON_SIMDJSON_INLINE bool is_digit(char c) { return (unsigned char)(c - '0') < 10; }
static TFSJSON_SIMDJSON_INLINE bool is_container(char c) { return c == '[' || c == '{'; }
static const char* skip_spaces(const char* p, const char* end) {
    while (p < end && is_space(*p)) {
        p++;
    }
    return p;
}
static const char* skip_digits(const char* p, const char* end) {
    while (p < end && is_digit(*p)) {
        p++;
    }
    return p;
}

/* If the current place is in a number or literal which is not valid, or before such a literal, go to its end */
static bool skip_token(tfsjson_parser& p, const char* end) {
    const char* c = p.buf;
    if (!p.len || (p.flags & need_comma && (characters[(unsigned char)c[-1]] & is_end || c[-1] == '"'))) {
        return false;
    }
    while (c < end && !(characters[(unsigned char)*c] & is_end) && *c != '"') {
        c++;
    }
    if (c == p.buf) {
        return false;
    }
    p.buf = c;
    p.len = (unsigned)(end - c);
    p.flags = (p.flags & no_type) | need_comma;
    p.known = p.after = 0;
    return true;
}

/** -------------------------------------------------------------------------
        Strings: UTF-8 and control characters
------------------------------------------------------------------------- **/

/* Bytes of a character after the first one, which is not ASCII. 0 if it is not valid */
static size_t utf8_following(const unsigned char* p, size_t len) {
    const unsigned c = p[0], next = len > 1 ? p[1] : 0;
    if (c < 0xE0) {
        return c >= 0xC2 && (next & 0xC0) == 0x80 ? 1 : 0;
    }
    if (len < 3 || (p[2] & 0xC0) != 0x80) {
        return 0;
    }
    if (c < 0xF0) {
        return next >= (c == 0xE0 ? 0xA0 : 0x80) && next <= (c == 0xED ? 0x9F : 0xBF) ? 2 : 0; /* Not too long, no surrogate */
    }
    return c <= 0xF4 && len >= 4 && (p[3] & 0xC0) == 0x80 && next >= (c == 0xF0 ? 0x90 : 0x80) && next <= (c == 0xF4 ? 0x8F : 0xBF) ? 3 : 0;
}

static bool is_utf8(const char* buf, size_t len) {
    const unsigned char* p = (const unsigned char*)buf;
    const unsigned char* const end = p + len;
    while (p < end) {
        uint64_t x;
        if (end - p >= 8 && (std::memcpy(&x, p, 8), !(x & 0x8080808080808080ULL))) {
            p += 8;
        }
        else if (*p < 0x80) {
            p++;
        }
        else {
            const size_t following = utf8_following(p, (size_t)(end - p));
            if (!following) {
                return false;
            }
            p += 1 + following;
        }
    }
    return true;
}

/* 4 hexadecimal digits, -1 if they are not */
static int hexadecimal(const char* p, const char* end) {
    int result = 0;
    if (end - p < 4) {
        return -1;
    }
    for (int i = 0; i < 4; i++) {
        const int digit = is_digit(p[i]) ? p[i] - '0' : (unsigned char)((p[i] | 0x20) - 'a') < 6 ? (p[i] | 0x20) - 'a' + 10 : -1;
        if (digit < 0) {
            return -1;
        }
        result = result << 4 | digit;
    }
    return result;
}

/* Decode an escape sequence which is not a simple one, p is its backslash. p is NULL in the result if it is not valid */
struct decoded_escape {
    const char* p;
    char*       out;
};
static TFSJSON_SIMDJSON_COLD decoded_escape decode_escape(char* out, const char* p, const char* end, int mode) {
    decoded_escape result = { nullptr, out };
    int32_t c = end - p >= 2 && p[1] == 'u' ? hexadecimal(p + 2, end) : -1;
    p += 6;
    if ((c & ~0x7FF) == 0xD800) {
        const int32_t low = c < 0xDC00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u' ? hexadecimal(p + 2, end) : -1;
        if ((low & ~0x3FF) == 0xDC00) {
            p += 6;
            c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
        }
        else if (mode != state::wobbly) {
            c = mode == state::replacement ? 0xFFFD : -1;
        }
    }
    if (c < 0) {
        return result;
    }
    if (c < 0x80) {
        *out++ = (char)c;
    }
    else {
        const int following = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
        *out++ = (char)((0xFF00 >> (following + 1) & 0xFF) | c >> 6 * following);
        for (int i = following - 1; i >= 0; i--) {
            *out++ = (char)(0x80 | (c >> 6 * i & 0x3F));
        }
    }
    result.p = p;
    result.out = out;
    return result;
}

static std::string_view bad_text(error_code e) { return std::string_view(nullptr, e); }

/* Copy, decode and check a string. Nothing is read after its end, out has the same size and nothing is written after it
 * If there are several errors, UTF8_ERROR is the last one: this is the same with blocks */
static std::string_view read_text(char* out, const char* p, size_t len, int mode) {
    char* const first = out;
    const char* const end = p + len;
    bool is_valid = true;
    while (p < end) {
        const unsigned char c = (unsigned char)*p;
        if (c == '\\') {
            const char x = end - p >= 2 ? escapes[characters[(unsigned char)p[1]] >> escape_offset] : 0;
            if (x) {
                *out++ = x;
                p += 2;
                continue;
            }
            const decoded_escape next = decode_escape(out, p, end, mode);
            if (!next.p) {
                return bad_text(STRING_ERROR);
            }
            p = next.p;
            out = next.out;
        }
        else if (c >= 0x80) {
            const size_t following = utf8_following((const unsigned char*)p, (size_t)(end - p));
            is_valid &= following != 0;
            std::memcpy(out, p, 1 + following);
            p += 1 + following;
            out += 1 + following;
        }
        else if (c < 0x20) {
            return bad_text(UNESCAPED_CHARS);
        }
        else {
            /* 8 bytes: the highest bit of a byte is set if it is a backslash, a control character or not ASCII */
            const uint64_t ones = ~(uint64_t)0 / 0xFF;
            uint64_t x;
            if (end - p >= 8 && (std::memcpy(&x, p, 8), !(((x - ones * 0x20) | ((x ^ ones * '\\') - ones) | x) & ones * 0x80))) {
                std::memcpy(out, p, 8);
                p += 8;
                out += 8;
            }
            else {
                *out++ = *p++;
            }
        }
    }
    return is_valid ? std::string_view(first, (size_t)(out - first)) : bad_text(UTF8_ERROR);
}

/* Blocks: a comparison sets all the bits of the bytes which are found, mask() has a bit per byte */
#if defined(TFSJSON_SIMDJSON_AVX2)
    typedef __m256i block;
    #define TFSJSON_SIMDJSON_BLOCK TFSJSON_SIMDJSON_TARGET static TFSJSON_SIMDJSON_INLINE
    TFSJSON_SIMDJSON_BLOCK block load(const char* p) { return _mm256_loadu_si256((const __m256i*)(const void*)p); }
    TFSJSON_SIMDJSON_BLOCK void store(char* p, block x) { _mm256_storeu_si256((__m256i*)(void*)p, x); }
    TFSJSON_SIMDJSON_BLOCK block all(unsigned char c) { return _mm256_set1_epi8((char)c); }
    TFSJSON_SIMDJSON_BLOCK block both(block x, block y) { return _mm256_and_si256(x, y); }
    TFSJSON_SIMDJSON_BLOCK block either(block x, block y) { return _mm256_or_si256(x, y); }
    TFSJSON_SIMDJSON_BLOCK block lowest(block x, block y) { return _mm256_min_epu8(x, y); }
    TFSJSON_SIMDJSON_BLOCK block highest(block x, block y) { return _mm256_max_epu8(x, y); }
    TFSJSON_SIMDJSON_BLOCK block equal(block x, block y) { return _mm256_cmpeq_epi8(x, y); }
    TFSJSON_SIMDJSON_BLOCK block lower(block x, block y) { return _mm256_cmpgt_epi8(y, x); } /* Signed: 0x80 to 0xBF are the lowest ones */
    TFSJSON_SIMDJSON_BLOCK uint64_t mask(block x, block y) { return (unsigned)_mm256_movemask_epi8(x) | (uint64_t)(unsigned)_mm256_movemask_epi8(y) << 32; }
    TFSJSON_SIMDJSON_BLOCK bool is_found(block x) { return _mm256_movemask_epi8(x) != 0; }
#elif defined(TFSJSON_SIMDJSON_NEON)
    typedef uint8x16_t block;
    #define TFSJSON_SIMDJSON_BLOCK static TFSJSON_SIMDJSON_INLINE
    TFSJSON_SIMDJSON_BLOCK block load(const char* p) { return vld1q_u8((const uint8_t*)p); }
    TFSJSON_SIMDJSON_BLOCK void store(char* p, block x) { vst1q_u8((uint8_t*)p, x); }
    TFSJSON_SIMDJSON_BLOCK block all(unsigned char c) { return vdupq_n_u8(c); }
    TFSJSON_SIMDJSON_BLOCK block both(block x, block y) { return vandq_u8(x, y); }
    TFSJSON_SIMDJSON_BLOCK block either(block x, block y) { return vorrq_u8(x, y); }
    TFSJSON_SIMDJSON_BLOCK block lowest(block x, block y) { return vminq_u8(x, y); }
    TFSJSON_SIMDJSON_BLOCK block highest(block x, block y) { return vmaxq_u8(x, y); }
    TFSJSON_SIMDJSON_BLOCK block equal(block x, block y) { return vceqq_u8(x, y); }
    TFSJSON_SIMDJSON_BLOCK block lower(block x, block y) { return vcltq_s8(vreinterpretq_s8_u8(x), vreinterpretq_s8_u8(y)); }
    TFSJSON_SIMDJSON_BLOCK uint64_t mask(block x, block y) {
        const block bits = vreinterpretq_u8_u64(vdupq_n_u64(0x8040201008040201ULL));
        x = vpaddq_u8(vandq_u8(x, bits), vandq_u8(y, bits));
        x = vpaddq_u8(x, x);
        return vgetq_lane_u32(vreinterpretq_u32_u8(vpaddq_u8(x, x)), 0);
    }
    TFSJSON_SIMDJSON_BLOCK bool is_found(block x) { return vmaxvq_u8(x) != 0; }
#elif defined(TFSJSON_SIMDJSON_SIMD128)
    typedef v128_t block;
    #define TFSJSON_SIMDJSON_BLOCK static TFSJSON_SIMDJSON_INLINE
    TFSJSON_SIMDJSON_BLOCK block load(const char* p) { return wasm_v128_load(p); }
    TFSJSON_SIMDJSON_BLOCK void store(char* p, block x) { wasm_v128_store(p, x); }
    TFSJSON_SIMDJSON_BLOCK block all(unsigned char c) { return wasm_u8x16_splat(c); }
    TFSJSON_SIMDJSON_BLOCK block both(block x, block y) { return wasm_v128_and(x, y); }
    TFSJSON_SIMDJSON_BLOCK block either(block x, block y) { return wasm_v128_or(x, y); }
    TFSJSON_SIMDJSON_BLOCK block lowest(block x, block y) { return wasm_u8x16_min(x, y); }
    TFSJSON_SIMDJSON_BLOCK block highest(block x, block y) { return wasm_u8x16_max(x, y); }
    TFSJSON_SIMDJSON_BLOCK block equal(block x, block y) { return wasm_i8x16_eq(x, y); }
    TFSJSON_SIMDJSON_BLOCK block lower(block x, block y) { return wasm_i8x16_lt(x, y); }
    TFSJSON_SIMDJSON_BLOCK uint64_t mask(block x, block y) { return (unsigned)wasm_i8x16_bitmask(x) | (unsigned)wasm_i8x16_bitmask(y) << 16; }
    TFSJSON_SIMDJSON_BLOCK bool is_found(block x) { return wasm_v128_any_true(x); }
#endif

#ifdef TFSJSON_SIMDJSON_BLOCK
enum { block_size = sizeof(block) };
/* x >= c */
TFSJSON_SIMDJSON_BLOCK block from(block x, unsigned char c) { return equal(highest(x, all(c)), x); }

static TFSJSON_SIMDJSON_INLINE unsigned first_bit(uint64_t x) {
#if defined(_MSC_VER) && !defined(__clang__)
    unsigned long result;
    _BitScanForward64(&result, x);
    return result;
#else
    return (unsigned)__builtin_ctzll(x);
#endif
}

/* UTF-8 characters which are not valid, the 3 bytes before p are readable. A byte must be a continuation only if it is after the start of a character long
 * enough, and some values of the first 2 bytes are not used. A character which is cut at the end is found with the next block */
TFSJSON_SIMDJSON_BLOCK block bad_utf8(const char* p) {
    const block x = load(p), x1 = load(p - 1);
    const block expected = either(from(x1, 0xC0), either(from(load(p - 2), 0xE0), from(load(p - 3), 0xF0)));
    const block bad = either(equal(lower(x, all(0xC0)), equal(expected, all(0))), either(equal(both(x, all(0xFE)), all(0xC0)), from(x, 0xF5)));
    const block bad_3 = either(both(equal(x1, all(0xE0)), lower(x, all(0xA0))), both(equal(x1, all(0xED)), from(x, 0xA0)));
    const block bad_4 = either(both(equal(x1, all(0xF0)), lower(x, all(0x90))), both(equal(x1, all(0xF4)), from(x, 0x90)));
    return either(bad, either(bad_3, bad_4));
}
/* The 3 bytes before p are readable, and block_size bytes after the end. The first one is also checked, it must be ASCII or the start of a character */
TFSJSON_SIMDJSON_TARGET static bool is_utf8_by_blocks(const char* p, size_t len) {
    block bad = all(0);
    for (; len >= block_size; p += block_size, len -= block_size) {
        bad = either(bad, bad_utf8(p));
    }
    return !(mask(bad_utf8(p), all(0)) << (63 - len)) && !is_found(bad);
}

/* The compilers must not compute again the constants at each step */
#if defined(__GNUC__) && !defined(__clang__) && defined(TFSJSON_SIMDJSON_AVX2)
    #define TFSJSON_SIMDJSON_KEEP(x) __asm__("" : "+x"(x))
#else
    #define TFSJSON_SIMDJSON_KEEP(x) (void)0
#endif

/* Same as read_text(), by blocks: 2 blocks after the end are read and written, and the 3 bytes before p may be read
 * The checks are done on 2 blocks at once, then what is found is used up to the last one. Escape sequences change the place of what follows, so there is a
 * copy after each one. UTF-8: only the characters of 2 bytes are checked here, as the longer ones are the unusual case, then all is checked again if needed */
TFSJSON_SIMDJSON_TARGET static std::string_view read_text_by_blocks(char* out, const char* p, size_t len, int mode) {
    block backslash = all('\\'), control = all(0x1F), first_2 = all(0xC0), last_1 = all(0xBF), even = all(0xFE);
    block bad = all(0), high = all(0);
    const char* const begin = p;
    const char* const end = p + len;
    char* const first = out;
    uint64_t found = 0, bad_last = 0;
    TFSJSON_SIMDJSON_KEEP(backslash);
    TFSJSON_SIMDJSON_KEEP(control);
    TFSJSON_SIMDJSON_KEEP(first_2);
    TFSJSON_SIMDJSON_KEEP(last_1);
    TFSJSON_SIMDJSON_KEEP(even);
    for (;;) {
        const block x = load(p), y = load(p + block_size);
        store(out, x);
        store(out + block_size, y);
        if (!found) {
            const size_t left = (size_t)(end - p);
            const block x1 = load(p - 1), y1 = load(p + block_size - 1);
            /* A byte must be a continuation only if it is after the start of a character, 0xC0 and 0xC1 are not used */
            const block bad_x = either(equal(lower(x, first_2), equal(lowest(x1, last_1), x1)), equal(both(x, even), first_2));
            const block bad_y = either(equal(lower(y, first_2), equal(lowest(y1, last_1), y1)), equal(both(y, even), first_2));
            high = highest(high, highest(x, y));
            found = mask(either(equal(x, backslash), equal(lowest(x, control), x)), either(equal(y, backslash), equal(lowest(y, control), y)));
            if (left < 2 * block_size) {
                found |= (uint64_t)1 << left;
                bad_last = mask(bad_x, bad_y) << (63 - left);
            }
            else {
                bad = either(bad, either(bad_x, bad_y));
                if (!found) {
                    p += 2 * block_size;
                    out += 2 * block_size;
                    continue;
                }
            }
        }
        const unsigned i = first_bit(found);
        found >>= i;
        p += i;
        out += i;
        if (p == end) {
            break;
        }
        if (!simdjson_likely(*p == '\\')) {
            return bad_text(UNESCAPED_CHARS);
        }
        *out = escapes[characters[(unsigned char)p[1]] >> escape_offset];
        if (simdjson_likely(*out)) {
            out++;
            p += 2;
            found >>= 2;
            continue;
        }
        const decoded_escape next = decode_escape(out, p, end, mode);
        if (!next.p) {
            return bad_text(STRING_ERROR);
        }
        found >>= next.p - p;
        p = next.p;
        out = next.out;
    }
    if (!simdjson_likely(!bad_last && !is_found(either(bad, from(high, 0xE0)))) && !is_utf8_by_blocks(begin, len)) {
        return bad_text(UTF8_ERROR);
    }
    return std::string_view(first, (size_t)(out - first));
}
#endif

/** -------------------------------------------------------------------------
        Strings: memory of the parser
------------------------------------------------------------------------- **/

/* Can the blocks be used? */
#if defined(TFSJSON_SIMDJSON_AVX2) && !defined(__AVX2__)
static void cpuid(unsigned* info, unsigned leaf) {
#if defined(__GNUC__)
    __asm__ __volatile__("cpuid" : "=a"(info[0]), "=b"(info[1]), "=c"(info[2]), "=d"(info[3]) : "a"(leaf), "c"(0));
#else
    __cpuidex((int*)info, (int)leaf, 0);
#endif
}
static unsigned xgetbv() {
#if defined(__GNUC__)
    unsigned low, high;
    __asm__ __volatile__("xgetbv" : "=a"(low), "=d"(high) : "c"(0));
    (void)high;
    return low;
#else
    return (unsigned)_xgetbv(0);
#endif
}
static bool detect() {
    unsigned info[4];
    cpuid(info, 0);
    if (info[0] < 7) {
        return false;
    }
    cpuid(info, 1);
    if ((info[2] & 0x18000000) != 0x18000000 || (xgetbv() & 6) != 6) { /* AVX, and its registers are saved by the system */
        return false;
    }
    cpuid(info, 7);
    return (info[1] & 0x128) == 0x128; /* BMI1, AVX2, BMI2 */
}
static bool has_blocks() {
    static const bool result = detect();
    return result;
}
#elif defined(TFSJSON_SIMDJSON_BLOCK)
static bool has_blocks() { return true; }
#endif

/* Long string, or with escape sequences or other characters than ASCII, or near the end of the content */
std::string_view state::text_slow(const char* buf, unsigned len, int mode) noexcept {
    const size_t offset = (size_t)(buf - begin), size = (size_t)root + margin;
#ifdef TFSJSON_SIMDJSON_BLOCK
    if (simdjson_likely((uintptr_t)buf + len <= last_end && offset >= decoded_end)) {
        decoded_end = offset + len;
        return read_text_by_blocks(memory + size + offset, buf, len, mode);
    }
#endif
    return text_first(buf, len, mode);
}

/* First string of a content, or not by blocks */
std::string_view state::text_first(const char* buf, unsigned len, int mode) noexcept {
    const size_t offset = (size_t)(buf - begin), size = (size_t)root + margin;
    if (memory_size < 2 * size) {
        std::free(memory);
        memory = (char*)std::malloc(2 * size);
        memory_size = memory ? 2 * size : 0;
        if (!memory) {
            return bad_text(MEMALLOC);
        }
    }
    copy = (uintptr_t)memory - (uintptr_t)begin;
    last_32 = capacity >= 32 ? (uintptr_t)begin + capacity - 32 : 0;
    char* const out = memory + size + offset;
#ifdef TFSJSON_SIMDJSON_BLOCK
    if (capacity >= 2 * block_size && has_blocks()) {
        last_end = (uintptr_t)begin + capacity - 2 * block_size;
        if ((uintptr_t)buf + len <= last_end && offset >= 3) {
            /* A string may be read again: what is after it is not modified, if it was already provided */
            char after[2 * block_size];
            std::memcpy(after, out + len, sizeof(after));
            const std::string_view result = read_text_by_blocks(out, buf, len, mode);
            if (offset < decoded_end) {
                std::memcpy(out + len, after, sizeof(after));
            }
            else {
                decoded_end = offset + len;
            }
            return result;
        }
    }
#endif
    if (offset >= decoded_end) {
        decoded_end = offset + len;
    }
    return read_text(out, buf, len, mode);
}

/** -------------------------------------------------------------------------
        Numbers: all the rules, after the usual cases which are in the header
------------------------------------------------------------------------- **/

/* What is after a number, end is the end of the string if it is in a string */
static bool is_followed(const char* p, const char* end, bool is_in_string) { return p == end || (!is_in_string && characters[(unsigned char)*p] & is_end); }

static error_code read_double(const char* p, const char* end, bool is_in_string, tfsjson_string& s) {
    const char* digits;
    s.buf = p;
    p += p < end && *p == '-';
    digits = p;
    p = skip_digits(p, end);
    if (p == digits) {
        return INCORRECT_TYPE;
    }
    if (*digits == '0' && p - digits > 1) {
        return NUMBER_ERROR;
    }
    if (p < end && *p == '.') {
        digits = ++p;
        p = skip_digits(p, end);
        if (p == digits) {
            return NUMBER_ERROR;
        }
    }
    if (p < end && (*p | 0x20) == 'e') {
        p++;
        p += p < end && (*p == '-' || *p == '+');
        digits = p;
        p = skip_digits(p, end);
        if (p == digits) {
            return NUMBER_ERROR;
        }
    }
    s.len = (unsigned)(p - s.buf);
    s.flags = (unsigned)TFSJSON_NUMBER << TFSJSON_TYPE_OFFSET;
    return is_followed(p, end, is_in_string) ? SUCCESS : NUMBER_ERROR;
}

/* A negative integer is the same in result as when it is converted to uint64_t */
static error_code read_integer(const char* p, const char* end, bool is_in_string, bool is_signed, uint64_t& result) {
    const bool is_negative = is_signed && p < end && *p == '-';
    const char* const digits = p + is_negative;
    bool is_too_big = false;
    result = 0;
    for (p = digits; p < end && is_digit(*p); p++) {
        const unsigned digit = (unsigned)(*p - '0');
        is_too_big |= result > (UINT64_MAX - digit) / 10;
        result = result * 10 + digit;
    }
    if (p == digits || p - digits > (is_signed ? 19 : 20)) {
        return INCORRECT_TYPE;
    }
    if (*digits == '0' && p - digits > 1) {
        return NUMBER_ERROR;
    }
    if (!is_followed(p, end, is_in_string)) {
        return !is_in_string && (*p == '.' || (*p | 0x20) == 'e') ? INCORRECT_TYPE : NUMBER_ERROR;
    }
    if (is_too_big || (is_signed && result > (uint64_t)INT64_MAX + is_negative)) {
        return INCORRECT_TYPE;
    }
    result = is_negative ? 0 - result : result;
    return SUCCESS;
}

/* First digit which is not 0, and its exponent */
static const char* first_digit(const char* p, const char* end, long long& exponent) {
    bool is_after = false;
    const char* result = end;
    exponent = -1;
    for (; p < end && (*p | 0x20) != 'e'; p++) {
        if (!is_digit(*p)) {
            is_after |= *p != '-'; /* The decimal separator may be another character */
        }
        else {
            result = result == end && *p != '0' ? p : result;
            exponent += result == end ? -is_after : !is_after;
        }
    }
    exponent += p < end ? std::strtoll(std::string(p + 1, end).c_str(), nullptr, 10) : 0;
    return result;
}

/* Is the absolute value of a number lower (-1) or higher (1) than x, which is the middle of 2 float numbers and so has less than 130 digits? */
static int compare(const tfsjson_string& s, double x) {
    char text[160];
    const char* const a_end = s.buf + s.len;
    const char* const b_end = text + std::snprintf(text, sizeof(text), "%.130e", x);
    long long a_exponent, b_exponent;
    const char* a = first_digit(s.buf, a_end, a_exponent);
    const char* b = first_digit(text, b_end, b_exponent);
    if (a_exponent != b_exponent) {
        return a_exponent < b_exponent ? -1 : 1;
    }
    for (;;) {
        while (a < a_end && (*a | 0x20) != 'e' && !is_digit(*a)) {
            a++;
        }
        while (b < b_end && (*b | 0x20) != 'e' && !is_digit(*b)) {
            b++;
        }
        const bool is_a = a < a_end && is_digit(*a), is_b = b < b_end && is_digit(*b);
        const char c = is_a ? *a++ : '0', d = is_b ? *b++ : '0';
        if (c != d) {
            return c < d ? -1 : 1;
        }
        if (!is_a && !is_b) {
            return 0;
        }
    }
}

/* Nearest float. x is the nearest double, so this is the same except if x is exactly the middle of 2 float numbers */
static simdjson_result<float> nearest_float(const tfsjson_string& s, double x) {
    float result = (float)x;
    if (result != x && !std::isinf(result)) {
        const float other = std::nextafter(result, x > result ? HUGE_VALF : -HUGE_VALF);
        if (x - result == other - x) {
            const int found = compare(s, std::fabs(x));
            if (found && (std::fabs(other) > std::fabs(result)) == (found > 0)) {
                result = other;
            }
        }
    }
    return simdjson_result<float>(std::move(result), std::isinf(result) ? NUMBER_ERROR : SUCCESS);
}

simdjson_result<double> state::to_double_slow(place v, const tfsjson_string& s) noexcept {
    tfsjson_string number;
    double x;
    error_code e = read_double(s.buf, end, false, number);
    if (e || tfsjson_to_double(&number, &x)) {
        return failed(v, e ? e : NUMBER_ERROR);
    }
    return simdjson_result<double>(std::move(x));
}

simdjson_result<float> state::to_float(place v, const tfsjson_string& s) noexcept {
    double x;
    float y;
    SIMDJSON_TRY(to_double(v, s).get(x));
    const error_code e = nearest_float(s, x).get(y);
    return e ? simdjson_result<float>(failed(v, e)) : simdjson_result<float>(std::move(y));
}

/* simdjson reads only 21 characters if the document is an integer, or 22 with the quotes if it is in a string */
static error_code integer_error(place v, unsigned len, error_code e) { return e == INCORRECT_TYPE && v.level() == state::root_level && len > 21 ? NUMBER_ERROR : e; }

simdjson_result<uint64_t> state::to_uint64_slow(place v, const tfsjson_string& s) noexcept {
    uint64_t x;
    const error_code e = integer_error(v, s.len, read_integer(s.buf, end, false, false, x));
    return e ? simdjson_result<uint64_t>(failed(v, e)) : simdjson_result<uint64_t>(std::move(x));
}

simdjson_result<int64_t> state::to_int64_slow(place v, const tfsjson_string& s) noexcept {
    uint64_t x;
    const error_code e = integer_error(v, s.len, read_integer(s.buf, end, false, true, x));
    return e ? simdjson_result<int64_t>(failed(v, e)) : simdjson_result<int64_t>((int64_t)x);
}

simdjson_result<double> state::double_in_string(place v, tfsjson_string& s) noexcept {
    tfsjson_string number;
    double x;
    SIMDJSON_TRY(scalar(v, json_type::string, s));
    error_code e = read_double(s.buf, s.buf + s.len, true, number);
    if (e || tfsjson_to_double(&number, &x)) {
        return failed(v, e ? e : NUMBER_ERROR);
    }
    return simdjson_result<double>(std::move(x));
}

simdjson_result<float> state::float_in_string(place v, tfsjson_string& s) noexcept {
    double x;
    float y;
    SIMDJSON_TRY(double_in_string(v, s).get(x));
    const error_code e = nearest_float(s, x).get(y);
    return e ? simdjson_result<float>(failed(v, e)) : simdjson_result<float>(std::move(y));
}

simdjson_result<uint64_t> state::uint64_in_string(place v, tfsjson_string& s) noexcept {
    uint64_t x;
    SIMDJSON_TRY(scalar(v, json_type::string, s));
    const error_code e = integer_error(v, s.len + 1, read_integer(s.buf, s.buf + s.len, true, false, x));
    return e ? simdjson_result<uint64_t>(failed(v, e)) : simdjson_result<uint64_t>(std::move(x));
}

simdjson_result<int64_t> state::int64_in_string(place v, tfsjson_string& s) noexcept {
    uint64_t x;
    SIMDJSON_TRY(scalar(v, json_type::string, s));
    const error_code e = integer_error(v, s.len + 1, read_integer(s.buf, s.buf + s.len, true, true, x));
    return e ? simdjson_result<int64_t>(failed(v, e)) : simdjson_result<int64_t>((int64_t)x);
}

simdjson_result<bool> state::is_integer(place v, bool is_document) noexcept {
    const char* const first = v.start() + (*v.start() == '-');
    const char* const last = skip_digits(first, end);
    if (first == last) {
        return NUMBER_ERROR;
    }
    if (is_document && raw_token(v).size() != (size_t)(limit - v.start())) {
        return TRAILING_CONTENT;
    }
    return is_followed(last, end, false);
}

simdjson_result<number_type> state::type_of_number(place v, bool is_document) noexcept {
    const bool is_negative = *v.start() == '-';
    uint64_t x;
    bool is_an_integer;
    SIMDJSON_TRY(is_integer(v, is_document).get(is_an_integer));
    if (!is_an_integer) {
        return simdjson_result<number_type>(number_type::floating_point_number);
    }
    switch (read_integer(v.start(), end, false, is_negative, x)) {
        case SUCCESS:
            return simdjson_result<number_type>(!is_negative && x > (uint64_t)INT64_MAX ? number_type::unsigned_integer : number_type::signed_integer);
        case NUMBER_ERROR:
            return NUMBER_ERROR;
        default:
            return simdjson_result<number_type>(number_type::big_integer);
    }
}

error_code state::get_number(place v, tfsjson_string& s, ondemand::number& result) noexcept {
    SIMDJSON_TRY(type_of_number(v, false).get(result.type));
    if (result.type == number_type::big_integer) {
        return v.start()[*v.start() == '-'] == '0' ? NUMBER_ERROR : BIGINT_ERROR;
    }
    SIMDJSON_TRY(scalar(v, json_type::number, s));
    if (result.type == number_type::floating_point_number) {
        return to_double(v, s).get(result.payload.floating_point_number);
    }
    if (result.type == number_type::unsigned_integer) {
        return to_uint64(v, s).get(result.payload.unsigned_integer);
    }
    return to_int64(v, s).get(result.payload.signed_integer);
}

/** -------------------------------------------------------------------------
        Current place
------------------------------------------------------------------------- **/

error_code state::start(const char* buf, size_t len, size_t total) noexcept {
    error = EMPTY;
    limit = buf + len;
    while (len && is_space(buf[len - 1])) {
        len--;
    }
    if (len > SIMDJSON_MAXSIZE_BYTES) {
        return error = CAPACITY;
    }
    if (tfsjson_init(&p, buf, (unsigned)len, 0) == TFSJSON_MORE) {
        return error;
    }
    begin = p.buf;
    end = begin + p.len;
    root = p.len;
    capacity = (total > len ? total : len) - (size_t)(begin - buf);
    last_32 = last_end = 0; /* Known with the first string */
    decoded_end = 3; /* See read_text_by_blocks() */
    for (unsigned i = 1; starts[i]; i++) {
        starts[i] = 0;
    }
    error = SUCCESS;
    rewind();
    return SUCCESS;
}

void state::rewind() noexcept {
    if (!error) {
        p.buf = begin;
        p.len = root;
        p.flags = is_pending | no_type;
        p.depth = root_level;
        p.types = 1;
        p.known = p.after = 0;
        p.strings = 0;
    }
}

/* Nothing more can be read: no value is at the current place, and no array or object is the current one */
error_code state::set_error(error_code e) noexcept {
    p.len = 0;
    p.depth = root_level;
    p.flags = need_comma;
    return error = e;
}

/* Same as with simdjson: if the current place is the start of an empty array or object, it becomes the end of this array or object */
void state::leave_empty() noexcept {
    if (!error && !(p.flags & (is_pending | need_comma))) {
        const char* const next = skip_spaces(p.buf, end);
        if (next < end && *next == p.buf[-1] + 2) {
            tfsjson_leave(&p);
        }
    }
}

bool state::is_finished() noexcept {
    leave_empty();
    return !error && !p.len && p.depth == root_level;
}

int32_t state::depth() noexcept {
    leave_empty();
    return (int32_t)(p.depth >> 1) + (p.flags & is_pending || (!(p.flags & need_comma) && p.buf[-1] == '['));
}

simdjson_result<const char*> state::location() noexcept {
    leave_empty();
    const char* const next = skip_spaces(p.buf, limit);
    if (next == limit && !error) {
        return OUT_OF_BOUNDS;
    }
    return simdjson_result<const char*>((const char*)next);
}

/* Another parser at the start of a value, for the functions which do not change the current place */
static tfsjson_parser parser_at(const char* buf, unsigned len) {
    tfsjson_parser t;
    t.buf = buf;
    t.len = len;
    t.flags = is_pending;
    t.depth = state::root_level;
    t.types = 1;
    t.known = t.after = 0;
    t.strings = 0;
    return t;
}
static tfsjson_parser parser_at(place v) { return parser_at(v.start(), v.len()); }

/* Move to another place. An array or object containing this place is still the current one of its level only if this is known, else it is not
 * an error: functions of this array or object restart from its first element */
void state::move(unsigned len, unsigned level, unsigned flags) noexcept {
    const bool is_before = p.len <= len;
    unsigned types = 0, i = level >> 1;
    if (is_before && p.depth >= level && starts[i] > len && p.depth - level < 2 * 31) {
        types = p.types >> ((p.depth - level) >> 1);
    }
    for (; i && !(is_before && i <= p.depth >> 1 && starts[i] > len); i--) {
        starts[i] = 1;
    }
    if (types < 2) {
        types = 1;
        flags |= no_type; /* It is found by tfsjson with the next element */
    }
    p.buf = end - len;
    p.len = len;
    p.flags = flags;
    p.depth = level;
    p.types = types;
    p.known = p.after = 0;
    read_again = 0;
}

/* Leave the arrays and objects which are deeper than this level. What is skipped is not checked, except what is just after the current value */
error_code state::leave(unsigned level) noexcept {
    while (p.depth > level) {
        if (p.flags & need_comma) {
            skip_token(p, end);
            const char c = p.len ? *skip_spaces(p.buf, end) : ',';
            if (c != ',' && (c | 0x20) != '}') { /* 0x20: also "]" */
                return set_error(TAPE_ERROR);
            }
        }
        if (tfsjson_leave(&p)) {
            return set_error(INCOMPLETE_ARRAY_OR_OBJECT);
        }
    }
    return SUCCESS;
}

/* A document which is an array or object has another last character than its closing bracket */
error_code state::unclosed() noexcept { return set_error(INCOMPLETE_ARRAY_OR_OBJECT); }
error_code state::start_at_root(place v) noexcept {
    if (v.level() == root_level) {
        rewind();
        if (is_container(*v.start()) && end[-1] != *v.start() + 2) {
            return unclosed();
        }
    }
    return error;
}

enum { already_left = TFSJSON_END - 1 };
int state::next_after_leave(unsigned level) noexcept { return leave(level) ? (int)TFSJSON_MORE : p.depth < level ? (int)already_left : tfsjson_next(&p, &n); }

/* End of the array or object, or content which is not accepted by tfsjson. Same as with simdjson: a value which is not valid (NaN, nope, 1x...)
 * is an error only if it is requested */
int state::end_of_level(int result, unsigned level, char bracket) noexcept {
    while (!error) {
        if (result == already_left || (result == TFSJSON_END && p.depth < level && n.buf && *n.buf == bracket && !n.flags)) { /* Flags: after a comma */
            return finished;
        }
        if (result == TFSJSON_END && bracket == ']' && n.buf && n.flags) {
            /* No value after a comma: go back before the bracket */
            move((unsigned)(end - n.buf), level, 0);
            n.buf = nullptr;
            n.flags = 0;
            return next_not_valid(bracket);
        }
        if (result != TFSJSON_END || p.depth != level || n.buf) {
            return set_error(result == TFSJSON_MORE && p.flags & skip_mask ? INCOMPLETE_ARRAY_OR_OBJECT : TAPE_ERROR);
        }
        if (!(p.flags & (is_pending | need_comma))) {
            return next_not_valid(bracket);
        }

        /* In the previous value */
        if (!skip_token(p, end)) {
            return set_error(TAPE_ERROR);
        }
        result = tfsjson_next(&p, &n);
        if (!result && !n.buf == (bracket == ']')) {
            return SUCCESS;
        }
    }
    return error;
}

/* The next value is not valid, tfsjson is before it or before its name */
int state::next_not_valid(char bracket) noexcept {
    if (bracket == '}') {
        tfsjson_parser t = parser_at(current());
        if (*t.buf != '"' || tfsjson_value(&t, &n)) {
            return set_error(TAPE_ERROR);
        }
        p.buf = skip_spaces(skip_spaces(t.buf, end) + 1, end); /* After the colon */
        p.len = (unsigned)(end - p.buf);
        p.known = p.after = 0;
    }
    p.flags |= is_pending;
    if (characters[(unsigned char)*p.buf] & is_end) {
        /* Comma, colon or bracket instead of a value: nothing is read after it, whatever is the function of tfsjson which is called */
        if (p.len > skip_mask / skip_one) {
            return set_error(TAPE_ERROR);
        }
        p.flags |= skip_mask;
        error = TAPE_ERROR;
    }
    return SUCCESS;
}

/* The array or object is not at the current place, or has too many levels */
error_code state::enter_slow(place v) noexcept { return !error && is_entered(v) ? SUCCESS : restart(v); }

error_code state::restart(place v) noexcept {
    if (error) {
        return error;
    }
    move(v.len(), v.level() - 2, is_pending);
    if (tfsjson_enter(&p)) {
        return DEPTH_ERROR;
    }
    starts[v.level() >> 1] = v.len();
    return SUCCESS;
}

/* Go back before the value if the current place is just after it */
error_code state::failed(place v, error_code e) noexcept {
    tfsjson_parser t = parser_at(v);
    tfsjson_string s;
    if (!error && read_again != v.len() && p.len < v.len() && p.depth == v.level() && !tfsjson_value(&t, &s) && p.len == t.len) {
        move(v.len(), v.level(), is_pending);
    }
    return e;
}

/* The value is not at the current place, or has not this type */
error_code state::scalar_slow(place v, json_type type, tfsjson_string& s) noexcept {
    tfsjson_parser t = parser_at(v);
    if (type_of(v) != type) {
        return INCORRECT_TYPE;
    }
    if (error) {
        return error;
    }
    const int result = tfsjson_value(&t, &s);
    read_again = v.len();
    return !result ? SUCCESS : result == TFSJSON_MORE && type == json_type::string ? set_error(UNCLOSED_STRING) : INCORRECT_TYPE;
}

/** -------------------------------------------------------------------------
        Arrays and objects
------------------------------------------------------------------------- **/

static TFSJSON_SIMDJSON_INLINE bool is_same(const tfsjson_string& name, std::string_view key) { return name.len == key.size() && !std::memcmp(name.buf, key.data(), key.size()); }

error_code state::find(place v, std::string_view key) noexcept {
    int status;
    if (!is_in(v)) {
        if (is_entered(v)) {
            return error ? error : NO_SUCH_FIELD; /* All the fields were already read */
        }
        SIMDJSON_TRY(restart(v));
    }
    while (!(status = next(v.level(), '}'))) {
        if (is_same(n, key)) {
            return SUCCESS;
        }
    }
    return status == finished ? NO_SUCH_FIELD : error_code(status);
}

error_code state::find_unordered(place v, std::string_view key) noexcept {
    unsigned initial, flags;
    int status;
    bool is_first = is_at_first(v);
    if (!is_in(v)) {
        SIMDJSON_TRY(restart(v));
        is_first = true;
    }
    SIMDJSON_TRY(leave(v.level()));
    initial = p.len;
    flags = p.flags;
    while (!(status = next(v.level(), '}'))) {
        if (is_same(n, key)) {
            return SUCCESS;
        }
    }
    if (status != finished || is_first) {
        return status == finished ? NO_SUCH_FIELD : error_code(status);
    }

    /* From the start, up to the same place */
    SIMDJSON_TRY(restart(v));
    while (!(status = next(v.level(), '}')) && p.len >= initial) {
        if (is_same(n, key)) {
            return SUCCESS;
        }
    }
    move(initial, v.level(), flags);
    starts[v.level() >> 1] = v.len(); /* The end of the object may have been read */
    return NO_SUCH_FIELD;
}

error_code state::at(place v, size_t index) noexcept {
    int status;
    SIMDJSON_TRY(go_to_first(v));
    while (!(status = next(v.level(), ']')) && index) {
        index--;
    }
    return status == finished ? INDEX_OUT_OF_BOUNDS : error_code(status);
}

simdjson_result<size_t> state::count(place v, char bracket) noexcept {
    const tfsjson_parser saved_p = p;
    const tfsjson_string saved_n = n;
    size_t result = 0;
    int status;
    if (error) {
        return error;
    }

    /* Elements are only skipped, so nothing else is modified */
    p = parser_at(v);
    tfsjson_enter(&p);
    p.depth = v.level();
    while (!(status = next(v.level(), bracket))) {
        result++;
    }
    if (status != finished) {
        return error_code(status);
    }
    p = saved_p;
    n = saved_n;
    return simdjson_result<size_t>(std::move(result));
}

simdjson_result<bool> state::is_empty(place v, char bracket) noexcept {
    const char* const first = skip_spaces(v.start() + 1, end);
    if (error) {
        return error;
    }
    if (first == end) {
        return INCOMPLETE_ARRAY_OR_OBJECT;
    }
    return *first == bracket;
}

std::string_view state::raw_token(place v) noexcept {
    const char* const first = v.start();
    const char* last = first;
    if (*first == '"') {
        tfsjson_parser t = parser_at(v);
        tfsjson_string s;
        last = tfsjson_value(&t, &s) ? end : t.buf;
    }
    else if (characters[(unsigned char)*first] & is_end) {
        last++;
    }
    else {
        while (last < end && !(characters[(unsigned char)*last] & is_end) && *last != '"') {
            last++;
        }
    }
    return std::string_view(first, (size_t)(skip_spaces(last, limit) - first));
}

simdjson_result<std::string_view> state::raw_json(place v) noexcept {
    const char* const first = v.start();
    place inside(this, v.len(), v.level() + 2);
    tfsjson_parser t;
    if (error) {
        return error;
    }
    if (!is_container(*first)) {
        return v.level() == root_level ? trimmed(raw_token(v)) : simdjson_result<std::string_view>(raw_token(v));
    }
    if (p.len == v.len() && !tfsjson_enter(&p)) {
        starts[inside.level() >> 1] = v.len();
    }
    if (is_in(inside)) {
        SIMDJSON_TRY(leave(v.level()));
        return std::string_view(first, (size_t)(p.buf - first));
    }

    /* The current place is not changed */
    t = parser_at(v);
    if (tfsjson_enter(&t) || tfsjson_leave(&t)) {
        return INCOMPLETE_ARRAY_OR_OBJECT;
    }
    return std::string_view(first, (size_t)(t.buf - first));
}

/* All the content, from its start to its end */
walk::walk(place v) noexcept : raw(v.start()), count(0), it(*v.it), first(v.level()), is_before(true), p(v.it->p), n(v.it->n) { it.move(v.len(), v.level(), is_pending); }
walk::~walk() {
    it.error = SUCCESS;
    it.p = p;
    it.n = n;
    if (first == state::root_level) {
        it.rewind();
    }
}

error_code walk::read(const tfsjson_string& s) noexcept {
    SIMDJSON_TRY(it.text(s, 0).get(text));
    if (!(s.flags & TFSJSON_ENCODED)) {
        text = std::string_view(s.buf, s.len);
    }
    return SUCCESS;
}

error_code walk::next(event& result) noexcept {
    tfsjson_string s;
    error_code error;
    if (!is_before) {
        if (it.p.depth == first) {
            result = finished;
            return first == state::root_level && it.p.len ? TRAILING_CONTENT : SUCCESS;
        }
        uint32_t& level = levels[it.p.depth >> 1];
        const bool is_object = level & 1;
        const int status = tfsjson_next(&it.p, &it.n);
        count = level >> 1;
        if (status == TFSJSON_END && it.n.buf && *it.n.buf == (is_object ? '}' : ']') && !it.n.flags) { /* Flags: after a comma */
            result = is_object ? object_end : array_end;
            return SUCCESS;
        }
        if (status || !it.n.buf == is_object) {
            return status == TFSJSON_MORE ? INCOMPLETE_ARRAY_OR_OBJECT : TAPE_ERROR;
        }
        if (it.p.depth >> 1 >= it.max_depth) { /* An empty array or object is not counted */
            return DEPTH_ERROR;
        }
        level += 2;
        is_before = true;
        if (is_object) {
            result = key;
            return read(it.n);
        }
    }

    is_before = false;
    const place v = it.current();
    const json_type type = it.type_of(v);
    raw = v.start();
    switch (type) {
        case json_type::array:
        case json_type::object:
            if (tfsjson_enter(&it.p)) {
                return DEPTH_ERROR;
            }
            levels[it.p.depth >> 1] = type == json_type::object;
            result = type == json_type::object ? object_start : array_start;
            return SUCCESS;
        case json_type::string:
            SIMDJSON_TRY(it.scalar(v, type, s));
            result = string;
            return read(s);
        case json_type::number:
            error = it.get_number(v, s, value);
            if (error == BIGINT_ERROR) { /* validate() continues after it */
                SIMDJSON_TRY(it.scalar(v, type, s));
            }
            result = value.is_int64() ? int64 : value.is_uint64() ? uint64 : floating_point;
            return error;
        case json_type::boolean:
            result = boolean;
            return it.scalar(v, type, s) || !it.is_ended(s) ? *raw == 't' ? T_ATOM_ERROR : F_ATOM_ERROR : SUCCESS;
        case json_type::null:
            result = null;
            return it.scalar(v, type, s) || !it.is_ended(s) ? N_ATOM_ERROR : SUCCESS;
        default:
            return TAPE_ERROR;
    }
}

error_code state::validate() noexcept {
    walk x(root_place());
    walk::event e = walk::null;
    do {
        const error_code result = x.next(e);
        if (result && result != BIGINT_ERROR) {
            return result;
        }
    }
    while (e != walk::finished);
    return SUCCESS;
}

/** -------------------------------------------------------------------------
        JSON Pointer and JSONPath
------------------------------------------------------------------------- **/

/* Index of an element, from a part of a pointer */
static error_code to_index(std::string_view text, size_t& index) {
    index = 0;
    for (size_t i = 0; i < text.size(); i++) {
        const unsigned char digit = (unsigned char)(text[i] - '0');
        if (digit > 9) {
            return INCORRECT_TYPE;
        }
        if (i && text[0] == '0') {
            return INVALID_JSON_POINTER;
        }
        if (index > ((std::numeric_limits<size_t>::max)() - digit) / 10) {
            return INDEX_OUT_OF_BOUNDS;
        }
        index = index * 10 + digit;
    }
    return text.empty() ? INVALID_JSON_POINTER : SUCCESS;
}

/* Name of a field, from a part of a pointer: "~0" is "~" and "~1" is "/" */
static bool to_name(std::string_view text, std::string& name) {
    name.clear();
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] != '~') {
            name += text[i];
        }
        else if (++i < text.size() && (text[i] == '0' || text[i] == '1')) {
            name += text[i] == '0' ? '~' : '/';
        }
        else {
            return false;
        }
    }
    return true;
}

/* The value found is then at the current place */
error_code state::at_pointer(place v, std::string_view pointer) noexcept {
    SIMDJSON_TRY(start_at_root(v));
    do {
        const size_t next = pointer.find('/', 1);
        const std::string_view part = pointer.substr(1, next == std::string_view::npos ? next : next - 1);
        if (pointer[0] != '/') {
            return INVALID_JSON_POINTER;
        }
        if (*v.start() == '{') {
            std::string name;
            SIMDJSON_TRY(enter(v, '{'));
            if (part.find('~') == std::string_view::npos) {
                SIMDJSON_TRY(find_unordered(v, part));
            }
            else if (!to_name(part, name)) {
                return INVALID_JSON_POINTER;
            }
            else {
                SIMDJSON_TRY(find_unordered(v, std::string_view(name.data(), name.size())));
            }
        }
        else if (*v.start() == '[') {
            size_t index;
            if (part == "-") {
                return INDEX_OUT_OF_BOUNDS; /* After the last element */
            }
            SIMDJSON_TRY(to_index(part, index));
            SIMDJSON_TRY(enter(v, '['));
            SIMDJSON_TRY(at(v, index));
        }
        else {
            /* A document without field or element has no valid pointer, else there is no such field if the pointer is valid */
            std::string name;
            return v.level() != root_level && to_name(pointer, name) ? NO_SUCH_FIELD : INVALID_JSON_POINTER;
        }
        v = current();
        pointer = next == std::string_view::npos ? std::string_view() : pointer.substr(next);
    } while (!pointer.empty());
    return SUCCESS;
}

/* Converted to a pointer: names are between "." and "[" */
error_code state::at_path(place v, std::string_view path) noexcept {
    std::string pointer;
    size_t i = !path.empty() && path[0] == '$';
    SIMDJSON_TRY(error);
    if (i >= path.size() || (path[i] != '.' && path[i] != '[') || !is_container(*v.start())) {
        return INVALID_JSON_POINTER;
    }
    while (i < path.size()) {
        const bool is_bracket = path[i] == '[';
        const char quote = is_bracket && i + 1 < path.size() && (path[i + 1] == '\'' || path[i + 1] == '"') ? path[i + 1] : 0;
        if (is_bracket || path[i] == '.') {
            pointer += '/';
            i += quote ? 2 : 1;
        }
        for (; i < path.size() && (is_bracket ? path[i] != (quote ? quote : ']') : path[i] != '.' && path[i] != '['); i++) {
            if (path[i] == '~') {
                pointer += "~0";
            }
            else if (path[i] == '/') {
                pointer += "~1";
            }
            else {
                pointer += path[i];
            }
        }
        if (is_bracket) {
            i += quote && i < path.size();
            if (i >= path.size() || path[i] != ']') {
                return INVALID_JSON_POINTER;
            }
            i++;
        }
    }
    return at_pointer(v, std::string_view(pointer.data(), pointer.size()));
}

namespace {
struct path_part {
    std::string_view name;      /* Or index. "*": all the elements */
    bool             is_before; /* There is a "*" after this part */
};
}

/* Next part of a path, its name is empty if it is not valid */
static path_part next_part(std::string_view& path) {
    path_part result = { std::string_view(), false };
    size_t i = path[0] == '$', last;
    if (i < path.size() && path[i] == '.') {
        last = path.find_first_of(".[", ++i);
        last = last == std::string_view::npos ? path.size() : last;
        result.name = path.substr(i, last - i);
        path.remove_prefix(last);
    }
    else if (i + 1 < path.size() && path[i] == '[') {
        const char quote = path[++i];
        const bool is_quoted = quote == '\'' || quote == '"';
        i += is_quoted;
        last = is_quoted ? path.find(quote, i) : path[i] == '*' ? i + 1 : path.find_first_not_of("0123456789", i);
        if (last < path.size() && last + is_quoted < path.size() && path[last + is_quoted] == ']') {
            result.name = path.substr(i, last - i);
            path.remove_prefix(last + is_quoted + 1);
        }
    }
    result.is_before = path.find('*') != std::string_view::npos;
    return result;
}

/* Each part is in a deeper level, so there are less calls than levels */
static error_code for_each_part(state& it, place v, const path_part* part, const path_part* last, found_value callback) {
    const char bracket = *v.start() == '{' ? '}' : ']';
    if (!is_container(*v.start())) {
        return INVALID_JSON_POINTER;
    }
    SIMDJSON_TRY(it.enter(v, *v.start()));
    if (part->name == "*") {
        int status;
        SIMDJSON_TRY(it.go_to_first(v));
        while (!(status = it.next(v.level(), bracket))) {
            if (part == last) {
                callback.call(callback.callback, it.current());
                continue;
            }
            const error_code e = for_each_part(it, it.current(), part + 1, last, callback);
            if (e && e != NO_SUCH_FIELD && e != INDEX_OUT_OF_BOUNDS && e != INCORRECT_TYPE && e != INVALID_JSON_POINTER) {
                return e; /* Else this element has not the expected content, it is ignored */
            }
        }
        return status == state::finished ? SUCCESS : error_code(status);
    }
    error_code e;
    if (bracket == '}') {
        e = it.find_unordered(v, part->name);
    }
    else {
        size_t index;
        e = to_index(part->name, index);
        e = e == INCORRECT_TYPE ? INVALID_JSON_POINTER : e ? e : it.at(v, index);
    }
    if (e) {
        return part->is_before && (e == NO_SUCH_FIELD || e == INDEX_OUT_OF_BOUNDS) ? SUCCESS : e;
    }
    if (part == last) {
        callback.call(callback.callback, it.current());
        return SUCCESS;
    }
    return for_each_part(it, it.current(), part + 1, last, callback);
}

error_code state::for_each(place v, std::string_view path, found_value callback) noexcept {
    std::vector<path_part> parts;
    SIMDJSON_TRY(start_at_root(v));
    if (path == "$") {
        if (!is_container(*v.start())) {
            return v.level() == root_level ? SCALAR_DOCUMENT_AS_VALUE : INVALID_JSON_POINTER;
        }
        callback.call(callback.callback, v);
        return SUCCESS;
    }
    while (!path.empty()) {
        parts.push_back(next_part(path));
        if (parts.back().name.empty()) {
            return INVALID_JSON_POINTER;
        }
    }
    return parts.empty() ? INVALID_JSON_POINTER : for_each_part(*this, v, &parts.front(), &parts.back(), callback);
}

} /* internal */

/** -------------------------------------------------------------------------
        Content
------------------------------------------------------------------------- **/

padded_string::padded_string(size_t length) noexcept : buf(length + SIMDJSON_PADDING > length ? (char*)std::malloc(length + SIMDJSON_PADDING) : nullptr), len(buf ? length : 0) {
    if (buf) {
        std::memset(buf + len, 0, SIMDJSON_PADDING);
    }
}

padded_string::padded_string(const char* data, size_t length) noexcept : padded_string(data ? length : 0) {
    if (len) {
        std::memcpy(buf, data, len);
    }
}

bool padded_string::append(const char* data, size_t length) noexcept {
    if (length) {
        padded_string result(len + length);
        if (!result.len) {
            return false;
        }
        if (len) {
            std::memcpy(result.buf, buf, len);
        }
        std::memcpy(result.buf + len, data, length);
        swap(result);
    }
    return true;
}

padded_string_builder::padded_string_builder(size_t capacity_) noexcept : capacity(0) { reserve(capacity_); }

bool padded_string_builder::reserve(size_t needed) noexcept {
    if (needed > capacity) {
        char* const bigger = needed < (size_t)-1 - SIMDJSON_PADDING ? (char*)std::realloc(content.buf, needed + SIMDJSON_PADDING) : nullptr;
        if (!bigger) {
            return false;
        }
        content.buf = bigger;
        capacity = needed;
    }
    return true;
}

bool padded_string_builder::append(const char* data, size_t length) noexcept {
    const size_t needed = content.len + length;
    if (needed < length || (needed > capacity && !reserve(needed < capacity * 2 ? capacity * 2 : needed) && !reserve(needed))) {
        return false;
    }
    if (length) {
        std::memcpy(content.buf + content.len, data, length);
        content.len = needed;
    }
    return true;
}

padded_string padded_string_builder::convert() noexcept {
    if (content.buf) {
        std::memset(content.buf + content.len, 0, SIMDJSON_PADDING);
    }
    capacity = 0;
    return std::move(content);
}

padded_string_view slice_at(padded_string_view data, char delimiter, size_t block_size, size_t index) noexcept {
    size_t begin, end;
    if (!block_size || index > data.size() / block_size || index * block_size >= data.size()) {
        return padded_string_view();
    }
    begin = index * block_size;
    end = data.size() - begin > block_size ? begin + block_size : data.size();

    /* The start is after the first delimiter of the block. If there is no delimiter, this block is in the middle of a document which is in another part */
    if (begin) {
        const void* const found = std::memchr(data.data() + begin, delimiter, end - begin);
        if (!found) {
            return padded_string_view();
        }
        begin = (size_t)((const char*)found - data.data()) + 1;
    }
    if (end < data.size()) {
        const void* const found = std::memchr(data.data() + end, delimiter, data.size() - end);
        end = found ? (size_t)((const char*)found - data.data()) + 1 : data.size();
    }
    return begin < end ? padded_string_view(data.data() + begin, end - begin, data.capacity() - begin) : padded_string_view();
}

/* The size of the file is not requested, it is not available for all the files */
simdjson_result<padded_string> padded_string::load_file(void* file_) noexcept {
    std::FILE* const file = (std::FILE*)file_;
    padded_string result;
    size_t capacity = 65536, count;
    if (!file) {
        return IO_ERROR;
    }
    do {
        char* const bigger = (char*)std::realloc(result.buf, capacity + SIMDJSON_PADDING);
        if (!bigger) {
            std::fclose(file);
            return MEMALLOC;
        }
        result.buf = bigger;
        count = std::fread(result.buf + result.len, 1, capacity - result.len, file);
        result.len += count;
        capacity *= 2;
    } while (result.len == capacity / 2);
    std::memset(result.buf + result.len, 0, SIMDJSON_PADDING);
    const bool is_valid = !std::ferror(file);
    std::fclose(file);
    if (!is_valid) {
        return IO_ERROR;
    }
    return simdjson_result<padded_string>(std::move(result));
}

simdjson_result<padded_string> padded_string::load(std::string_view path) noexcept { return load_file(std::fopen(std::string(path.data(), path.size()).c_str(), "rb")); }
#if defined(_WIN32) && SIMDJSON_CPLUSPLUS17
simdjson_result<padded_string> padded_string::load(std::wstring_view path) noexcept { return load_file(_wfopen(std::wstring(path).c_str(), L"rb")); }
#endif

bool validate_utf8(const char* buf, size_t len) noexcept { return is_utf8(buf, len); }

/* In the next functions, as in simdjson, a backslash keeps the next character even if it is not in a string */
error_code minify(const char* buf, size_t len, char* dst, size_t& dst_len) noexcept {
    const char* const end = buf + len;
    char* out = dst;
    bool is_in_string = false;
    for (; buf < end; buf++) {
        if (is_in_string || !is_space(*buf)) {
            *out++ = *buf;
        }
        if (*buf == '"') {
            is_in_string = !is_in_string;
        }
        else if (*buf == '\\' && buf + 1 < end && (is_in_string || !is_space(buf[1]))) {
            *out++ = *++buf;
        }
    }
    dst_len = is_in_string ? 0 : (size_t)(out - dst);
    return is_in_string ? UNCLOSED_STRING : SUCCESS;
}

error_code strip_comments(const char* src, char* dst, size_t len) noexcept {
    bool is_in_string = false;
    char previous = ',';        /* Last character which is not a whitespace or in a comment */
    char* comma = nullptr;      /* Its place, if it is a comma after a value */
    for (size_t i = 0; i < len; i++) {
        const char c = src[i], next = i + 1 < len ? src[i + 1] : 0;
        if (c == '/' && !is_in_string && (next == '/' || next == '*')) {
            bool is_closed = next == '/';
            dst[i++] = ' ';
            dst[i++] = ' ';
            for (; i < len && !(next == '/' && (src[i] == '\n' || src[i] == '\r')); i++) {
                if (next == '*' && src[i] == '*' && i + 1 < len && src[i + 1] == '/') {
                    is_closed = true;
                    dst[i++] = ' ';
                    dst[i++] = ' ';
                    break;
                }
                dst[i] = src[i] == '\n' || src[i] == '\r' ? src[i] : ' ';
            }
            if (!is_closed) {
                return UNCLOSED_COMMENT;
            }
            i--;
            continue;
        }
        dst[i] = c;
        if (c == '\\' && i + 1 < len) {
            dst[++i] = previous = next;
            comma = nullptr;
        }
        else if (c == '"') {
            is_in_string = !is_in_string;
            previous = c;
            comma = nullptr;
        }
        else if (!is_in_string && !is_space(c)) {
            if (comma && (c == ']' || c == '}')) {
                *comma = ' ';
            }
            comma = c == ',' && previous != ',' && previous != ':' && !is_container(previous) ? dst + i : nullptr;
            previous = c;
        }
    }
    return is_in_string ? UNCLOSED_STRING : SUCCESS;
}

namespace ondemand {

std::ostream& operator<<(std::ostream& out, json_type type) {
    static const char* const names[] = { "unknown", "array", "object", "number", "string", "boolean", "null" };
    return out << ((unsigned)type < sizeof(names) / sizeof(*names) ? names[(unsigned)type] : names[0]);
}

std::ostream& operator<<(std::ostream& out, number_type type) {
    static const char* const names[] = { "floating-point number", "signed integer", "unsigned integer", "big integer" };
    const size_t i = (size_t)type - 1;
    return i < sizeof(names) / sizeof(*names) ? out << names[i] : out;
}

raw_json_string::raw_json_string(const uint8_t* buf) noexcept {
    s.buf = (const char*)buf;
    s.flags = (unsigned)TFSJSON_STRING << TFSJSON_TYPE_OFFSET;
    size_t len = 0;
    while (buf[len] != '"') {
        if (buf[len] == '\\') {
            s.flags |= TFSJSON_ENCODED;
            len++;
        }
        len++;
    }
    s.len = (unsigned)len;
}

bool raw_json_string::is_free_from_unescaped_quote(std::string_view target) noexcept {
    for (size_t i = 0; i < target.size(); i++) {
        if (target[i] == '"') {
            return false;
        }
        i += target[i] == '\\';
    }
    return true;
}

std::string_view field::key_raw_json_token() const noexcept {
    const char* last = second.start();
    while (*--last != ':') {
    }
    return std::string_view(first.s.buf - 1, (size_t)(last - first.s.buf) + 1);
}

/** -------------------------------------------------------------------------
        Document
------------------------------------------------------------------------- **/

simdjson_result<value> document::get_value() noexcept {
    SIMDJSON_TRY(check());
    const place v = it->root_place();
    if (!is_container(*v.start())) {
        return SCALAR_DOCUMENT_AS_VALUE;
    }
    if (it->end[-1] != *v.start() + 2) {
        return it->unclosed();
    }
    return value(v);
}

simdjson_result<std::string_view> document::raw_json_token() noexcept {
    SIMDJSON_TRY(check());
    return it->raw_token(it->root_place());
}

error_code document::validate() noexcept {
    SIMDJSON_TRY(check());
    return it->validate();
}

std::string document::to_debug_string() noexcept {
    if (!it) {
        return "document without content";
    }
    return "document [ position: " + std::to_string(it->p.buf - it->begin) + ", depth: " + std::to_string(current_depth()) + ", error: " + error_message(it->error) + " ]";
}

/** -------------------------------------------------------------------------
        Parser
------------------------------------------------------------------------- **/

error_code parser::start(const char* buf, size_t len, size_t capacity) noexcept {
    if (len > max_size) {
        return CAPACITY;
    }
    SIMDJSON_TRY(allocate(len, depth));
    it->max_depth = depth;
    return it->start(buf, len, capacity);
}

error_code parser::allocate(size_t new_capacity, size_t new_max_depth) noexcept {
    if (new_capacity > max_size || !new_max_depth || new_max_depth > SIMDJSON_MAX_DEPTH) {
        return CAPACITY;
    }
    if (!it) {
        it.reset(new (std::nothrow) state);
        if (!it) {
            return MEMALLOC;
        }
    }
    if (size < new_capacity) {
        size = new_capacity;
    }
    depth = new_max_depth;
    return SUCCESS;
}

simdjson_result<document> parser::iterate(padded_string_view json) noexcept {
    SIMDJSON_TRY(start(json.data(), json.size(), json.capacity()));
    return document(it.get());
}

static simdjson_result<std::string_view> unescape(const tfsjson_string& s, uint8_t*& dst, int mode) noexcept {
    std::string_view result = read_text((char*)dst, s.buf, s.len, mode);
    if (!result.data()) {
        return error_code(result.size());
    }
    dst += result.size();
    return simdjson_result<std::string_view>(std::move(result));
}
simdjson_result<std::string_view> parser::unescape(raw_json_string in, uint8_t*& dst, bool allow_replacement) const noexcept { return ondemand::unescape(in.s, dst, allow_replacement); }
simdjson_result<std::string_view> parser::unescape_wobbly(raw_json_string in, uint8_t*& dst) const noexcept { return ondemand::unescape(in.s, dst, state::wobbly); }

static std::unique_ptr<parser>& thread_parser() {
    static thread_local std::unique_ptr<parser> result;
    return result;
}
parser& parser::get_parser() {
    if (!thread_parser()) {
        thread_parser().reset(new parser);
    }
    return *thread_parser();
}
bool parser::release_parser() {
    const bool result = thread_parser() != nullptr;
    thread_parser().reset();
    return result;
}

/** -------------------------------------------------------------------------
        Several documents
------------------------------------------------------------------------- **/

simdjson_result<document_stream> parser::iterate_many(const char* buf, size_t len, size_t batch_size, stream_format format) noexcept {
    if (batch_size < MINIMAL_BATCH_SIZE) {
        batch_size = MINIMAL_BATCH_SIZE;
    }
    if (len >= 3 && !std::memcmp(buf, "\xEF\xBB\xBF", 3)) {
        buf += 3;
        len -= 3;
    }
    if (format == stream_format::comma_delimited_array) {
        while (len && is_space(*buf)) {
            buf++;
            len--;
        }
        while (len && is_space(buf[len - 1])) {
            len--;
        }
        if (len < 2 || *buf != '[' || buf[len - 1] != ']') {
            return TAPE_ERROR;
        }
        buf++;
        len -= 2;
        format = stream_format::comma_delimited;
    }
    return document_stream(*this, buf, len, batch_size, format);
}

document_stream::document_stream(parser& owner_, const char* buf_, size_t len_, size_t batch_size_, stream_format format_) noexcept
    : owner(&owner_), buf(buf_), len(len_), batch_size(batch_size_), format(format_), start(0), size(0), truncated(0), last_error(SUCCESS), is_finished(false) {}

document_stream::iterator document_stream::begin() noexcept {
    if (owner) {
        start = size = truncated = 0;
        is_finished = false;
        last_error = owner->allocate(batch_size, owner->max_depth());
        if (!last_error) {
            next();
        }
    }
    return iterator(this);
}

document_stream::iterator& document_stream::iterator::operator++() noexcept {
    stream->next();
    is_finished = stream->is_finished;
    return *this;
}

/* Next document: its end is searched before it is provided, so a document which is not complete is not provided */
void document_stream::next() noexcept {
    const char separator = format == stream_format::json_sequence ? 0x1E : format == stream_format::comma_delimited ? ',' : ' ';
    const char* p = buf + start + size;
    const char* const end = buf + len;
    int result;

    if (last_error) {
        is_finished = true;
        return;
    }
    if (size && doc.it->error) {
        last_error = doc.it->error; /* What is after an error is not read */
        return;
    }
    while (p < end && (is_space(*p) || *p == separator)) {
        p++;
    }
    start = (size_t)(p - buf);
    size = len - start;
    if (!size) {
        is_finished = true;
        return;
    }

    /* End of the document */
    const char* const last = p + (std::min)(size, batch_size);
    tfsjson_parser t = parser_at(p, (unsigned)(last - p));
    tfsjson_string s;
    if (is_container(*p)) {
        tfsjson_enter(&t);
        result = tfsjson_leave(&t);
        p = t.buf;
    }
    else if (*p == '"') {
        result = tfsjson_value(&t, &s);
        p = t.buf;
    }
    else if (characters[(unsigned char)*p] & is_end) {
        last_error = TAPE_ERROR;
        return;
    }
    else {
        while (p < last && !(characters[(unsigned char)*p] & is_end) && *p != '"' && *p != 0x1E) {
            p++;
        }
        result = p == last && last != end;
    }
    if (result) {
        truncated = size;
        last_error = last == end ? SUCCESS : CAPACITY;
        is_finished = last == end;
        return;
    }
    size = (size_t)(p - buf) - start;
    last_error = owner->start(buf + start, (size_t)(skip_spaces(p, end) - buf) - start, len - start);
    if (!last_error) {
        doc = document(owner->it.get());
    }
}

} /* ondemand */

namespace internal {

simdjson_result<std::string_view> trimmed(simdjson_result<std::string_view>&& x) noexcept {
    std::string_view s;
    SIMDJSON_TRY(std::move(x).get(s));
    while (!s.empty() && is_space(s.back())) {
        s.remove_suffix(1);
    }
    return simdjson_result<std::string_view>(std::move(s));
}

std::ostream& write(std::ostream& out, simdjson_result<std::string_view>&& x) {
    std::string_view s;
    const error_code e = trimmed(std::move(x)).get(s);
    if (e) {
#if SIMDJSON_EXCEPTIONS
        throw simdjson_error(e);
#else
        return out << e;
#endif
    }
    return out.write(s.data(), (std::streamsize)s.size());
}

} /* internal */
}

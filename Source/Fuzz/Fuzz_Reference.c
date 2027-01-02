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
 * Reference implementation for differential fuzzing
 *
 * Build the fuzzer with TFSXML_FUZZ_REFERENCE defined as the path of another
 * tfsxml.c (e.g. from the previous release, with its tfsxml.h in the same
 * directory) and this file, for comparing the traces of both implementations.
 *     -DTFSXML_FUZZ_REFERENCE=\"/path/to/reference/tfsxml.c\"
 */

#ifdef TFSXML_FUZZ_REFERENCE

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif

/* Reference API renamed */
#define tfsxml_init ref_tfsxml_init
#define tfsxml_next ref_tfsxml_next
#define tfsxml_attr ref_tfsxml_attr
#define tfsxml_value ref_tfsxml_value
#define tfsxml_enter ref_tfsxml_enter
#define tfsxml_leave ref_tfsxml_leave
#define tfsxml_decode ref_tfsxml_decode
#define tfsxml_strcmp_charp ref_tfsxml_strcmp_charp
#define tfsxml_strncmp_charp ref_tfsxml_strncmp_charp
#define tfsxml_strstr_charp ref_tfsxml_strstr_charp
#define tfsxml_text ref_tfsxml_text
#define tfsxml_local_name ref_tfsxml_local_name
#define tfsxml_prefix ref_tfsxml_prefix
#define tfsxml_strcmp_local_charp ref_tfsxml_strcmp_local_charp
#define tfsxml_strcmp_prefix_charp ref_tfsxml_strcmp_prefix_charp
#define tfsxml_feed ref_tfsxml_feed
#define tfsxml_finish ref_tfsxml_finish
#define tfsxml_type ref_tfsxml_type
#define tfsxml_equal ref_tfsxml_equal
#define tfsxml_decode_buffer ref_tfsxml_decode_buffer
#define tfsxml_to_int64 ref_tfsxml_to_int64
#define tfsxml_to_uint64 ref_tfsxml_to_uint64
#define tfsxml_to_double ref_tfsxml_to_double
#define tfsxml_to_bool ref_tfsxml_to_bool

/* Walker renamed */
#define REGRESSIONTEST_PREFIX ref_

#include TFSXML_FUZZ_REFERENCE

/* Version without a dedicated type for the parser */
#ifndef TFSXML_OK
    typedef tfsxml_string tfsxml_parser;
#endif

/* Version which gives an unsigned length to the function provided to tfsxml_decode() (_Generic: C11, or extension of GCC and Clang) */
static void decode_append(void* s, const char* buf, size_t len);
static void decode_append_unsigned(void* s, const char* buf, unsigned len) {
    decode_append(s, buf, len);
}
#undef tfsxml_decode
#define tfsxml_decode(s, v, func) ref_tfsxml_decode(s, v, _Generic(&ref_tfsxml_decode, \
    void (*)(void*, const tfsxml_string*, void (*)(void*, const char*, unsigned)): decode_append_unsigned, \
    default: func))

#include "RegressionTest/RegressionTest_Trace.c"

#else

/* Nothing to build, avoid an empty translation unit */
typedef int tfsxml_fuzz_reference_unused;

#endif

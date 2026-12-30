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
 * Tiny Fast Streamable JSON parser
 *
 * Same principles as tfsxml: no allocation, no copy, returned strings point to
 * the buffer provided by the caller, encoded content (escape sequences) is
 * decoded only on request.
 */

#ifndef TFSJSON_H
#define TFSJSON_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

/** -------------------------------------------------------------------------
        Splitting of the JSON content in blocks
------------------------------------------------------------------------- **/

/** Parser
 *
 * @param buf    pointer to the part of the buffer not yet consumed by the parser
 * @param len    length of this part
 * @param flags, depth, types, known  private data, can change between versions of the library
 *
 * @note use tfsjson_feed for providing more data
 *
 * @note this is not a validator, some malformed contents are accepted.
 *       When malformed content is detected, functions return -1 and the parser no longer advances: what was already provided
 *       is valid, the loops of the caller end, and priv->buf is at the malformed place (n->buf is NULL with tfsjson_next).
 *       tfsjson_leave skips the end of the malformed element, for continuing with the following ones.
 *       A closing bracket always closes the current level, even if it is not the expected one (e.g. "[1}")
 *       or if it is after a comma (e.g. "[1,]")
 *
 * @note at most 1023 levels can be entered, tfsjson_enter returns -1 for the next one (as if it was not possible to enter).
 *       It is then skipped by the next call, as any not entered element.
 *       A skip is limited to 2^23 - 1 levels, functions return -1 and the parser no longer advances for deeper content
 */
typedef struct tfsjson_parser {
    const char* buf;
    unsigned    len;
    unsigned    flags;
    unsigned    depth;
    unsigned    types;
    uint64_t    known;
} tfsjson_parser;

/** Part of the content (name, value), it points to the buffer of the caller
 *
 * @param buf    pointer to the content, not NUL terminated
 * @param len    length of the content
 * @param flags  private data, can change between versions of the library
 */
typedef struct tfsjson_string {
    const char* buf;
    unsigned    len;
    unsigned    flags;
} tfsjson_string;

/** Bit of tfsjson_string::flags, set if the content is not the same after decoding. If not set, buf and len are the decoded content */
#define TFSJSON_ENCODED 1u

/* Place of the type in tfsjson_string::flags, use tfsjson_type() */
#define TFSJSON_TYPE_OFFSET 1
#define TFSJSON_TYPE_MASK   7u

/** Type of a value */
typedef enum tfsjson_type_t {
    TFSJSON_NONE    = 0,
    TFSJSON_OBJECT  = 1,
    TFSJSON_ARRAY   = 2,
    TFSJSON_STRING  = 3,
    TFSJSON_NUMBER  = 4,
    TFSJSON_BOOLEAN = 5,
    TFSJSON_NULL    = 6
} tfsjson_type_t;

/** Values returned by the functions of the parser */
#define TFSJSON_OK    0  /* Done, the result is available */
#define TFSJSON_END  -1  /* Not available: end of the current level, no more attribute, no value, malformed content... */
#define TFSJSON_MORE  1  /* More data is needed, see tfsjson_feed and tfsjson_finish */

/** Initialize the parser
 *
 * @param priv      pointer to a tfsjson_parser dedicated instance, private use by the parser
 * @param buf       pointer to start of the buffer
 * @param len       length of the buffer
 * @param version   API version supported by the client, must be 0
 *
 * @return  0 if the parser is ready
 *          -1 if the content is not JSON or if the API version is not supported
 *          1 if need of more data (init must be called again, with the whole content)
 */
int tfsjson_init(tfsjson_parser* priv, const void* buf, unsigned len, unsigned version);

/** Provide more data
 *
 * @param priv  pointer to a tfsjson_parser dedicated instance
 * @param buf   pointer to the new buffer: the priv->len bytes not yet consumed (at priv->buf) followed by the new data
 * @param len   length of the new buffer (not consumed bytes included)
 *
 * @return  0 if the parser uses the new buffer
 *          -1 if the new buffer is shorter than what is not yet consumed (no change)
 *
 * @note to be used when a function returned 1, then the same function must be called again
 * @note strings previously provided still point to the old buffer
 */
int tfsjson_feed(tfsjson_parser* priv, const void* buf, unsigned len);

/** Indicate that there is no more data after the current buffer
 *
 * @param priv  pointer to a tfsjson_parser dedicated instance
 *
 * @return  0 if the whole content is already parsed (only whitespaces may remain)
 *          1 if some content is not yet parsed or is not complete
 *
 * @note it can be called just after tfsjson_init if the buffer has the whole content, or later when the end of the data is known
 * @note then a function returns 1 only if the content is truncated:
 *       tfsjson_next returns -1 (with n->buf set to NULL) instead of 1 at the end of a complete content,
 *       tfsjson_value returns a number ended by the end of the buffer
 */
int tfsjson_finish(tfsjson_parser* priv);

/** Get next element (member of an object, item of an array, or the root value)
 *
 * @param priv  pointer to a tfsjson_parser dedicated instance, private use by the parser
 * @param n  pointer to tfsjson_string instance receiving the element name,
 *           n->buf is NULL and n->len is 0 if the element has no name (item of an array, root value,
 *           or malformed member of an object: "{1}" and "{\"a\"}" have a value without name)
 *
 * @return  0 if an element is available at the current level
 *          -1 if no element is available at the current level, the parser is then at the upper level
 *          1 if need of more data
 *
 * @note the type of the element value is available with tfsjson_type(n)
 * @note the value of the previous element is skipped if it was not read
 * @note when -1 is returned at the end of the current element, n receives the closing bracket ("}" or "]", without type),
 *       n->buf is NULL if the content is refused
 * @note same as tfsxml_next, what follows the root value is parsed (e.g. one JSON value per line),
 *       so 1 is returned after the last root value, as more data may be available, or -1 if tfsjson_finish was called
 */
int tfsjson_next(tfsjson_parser* priv, tfsjson_string* n);

/** Get value of an element
 *
 * @param priv  pointer to a tfsjson_parser dedicated instance, private use by the parser
 * @param v  pointer to tfsjson_string instance receiving the value (without quotes if it is a string)
 *
 * @return  0 if a value is available for the current element
 *          -1 if no value is available for the current element
 *          1 if need of more data
 *
 * @note an object or an array has no value, tfsjson_enter can still be called
 * @note the end of a number is known only with the byte following it, so if the root value is a number
 *       it must be followed by e.g. a line feed, or tfsjson_finish must be called
 */
int tfsjson_value(tfsjson_parser* priv, tfsjson_string* v);

/** Enter in the element (object or array) in order to get sub-elements
 *
 * @param priv  pointer to a tfsjson_parser dedicated instance, private use by the parser
 *
 * @return  0 if it is possible to enter in an element
 *          -1 if it is not possible to enter in an element (tfsjson_value can still be called)
 */
int tfsjson_enter(tfsjson_parser* priv);

/** Leave the current parsed element (going to upper level)
 *
 * @param priv  pointer to a tfsjson_parser dedicated instance, private use by the parser
 *
 * @return  0 if it is possible to leave an element
 *          -1 if it is not possible to leave an element
 *          1 if need of more data
 *
 * @note the current element is the one entered with tfsjson_enter, the rest of its content is skipped
 * @note must not be called after tfsjson_next returned -1, the element is already left
 */
int tfsjson_leave(tfsjson_parser* priv);

/** Get the type of a value
 *
 * @param v  name provided by tfsjson_next or value provided by tfsjson_value
 *
 * @return  type of the corresponding value
 */
tfsjson_type_t tfsjson_type(const tfsjson_string* v);
#define tfsjson_type(v) ((tfsjson_type_t)(((v)->flags >> TFSJSON_TYPE_OFFSET) & TFSJSON_TYPE_MASK)) /* Without call */

/** -------------------------------------------------------------------------
        Handling the encoded JSON block
------------------------------------------------------------------------- **/

/** Convert encoded JSON block (name or value) to real content (encoded in UTF-8)
 *
 * @param s         opaque data transmitted to func
 * @param v         JSON content to decode
 * @param func      append function that will receive blocks of decoded content
 *
 * @param func_s    string to append to
 * @param func_buf  decoded content
 * @param func_len  length of the decoded content
 *
 * @note content other than strings is provided as is
 * @note invalid escape sequences are provided as is, lone surrogates are replaced by U+FFFD
 * @note see tfsjson_decode_string C++ function for an example of usage
 */
void tfsjson_decode(void* s, const tfsjson_string* v, void (*func)(void* func_s, const char* func_buf, unsigned func_len));

/** Convert encoded JSON block (name or value) to real content (encoded in UTF-8) in a buffer
 *
 * @param buf   buffer receiving the decoded content followed by a NUL character
 * @param size  size of the buffer
 * @param v     JSON content to decode
 *
 * @return  length of the whole decoded content (without the NUL character), the content is truncated if it is not lower than size
 *
 * @note the decoded content is never longer than the encoded one, a buffer of v->len + 1 bytes is always enough
 * @note the buffer must not be the parsed one
 */
unsigned tfsjson_decode_buffer(char* buf, unsigned size, const tfsjson_string* v);

/** -------------------------------------------------------------------------
        Conversion to numbers and booleans
------------------------------------------------------------------------- **/

/** Convert to an integer
 *
 * @param v       content to convert (name or value)
 * @param result  receives the value, not modified if the conversion is not possible
 *
 * @return  0 if the content is converted
 *          -1 if the content is not only an integer in base 10 (with optional sign and surrounding whitespaces) or if it is out of range
 *
 * @note content of strings is also converted, "1.0" and "1e3" are not integers, see tfsjson_to_double
 */
int tfsjson_to_int64(const tfsjson_string* v, int64_t* result);
int tfsjson_to_uint64(const tfsjson_string* v, uint64_t* result);

/** Convert to a floating point number
 *
 * @param v       content to convert (name or value)
 * @param result  receives the nearest value, not modified if the conversion is not possible
 *
 * @return  0 if the content is converted
 *          -1 if the content is not only a number (with optional surrounding whitespaces) or if it is too big
 *
 * @note does not depend on the locale, the decimal separator is always "."
 * @note with TFSJSON_NO_LIBC, the last digits may be different if the number has more than 15 digits or a big exponent
 */
int tfsjson_to_double(const tfsjson_string* v, double* result);

/** Convert to a boolean
 *
 * @param v       content to convert (name or value)
 * @param result  receives 1 ("true") or 0 ("false"), not modified if the conversion is not possible
 *
 * @return  0 if the content is converted
 *          -1 if the content is not a boolean
 */
int tfsjson_to_bool(const tfsjson_string* v, int* result);

/** -------------------------------------------------------------------------
        Helper functions related to tfsjson_string
------------------------------------------------------------------------- **/

/** Test if a content is equal to a string
 *
 * @param a  content to compare, it is decoded if needed
 * @param b  string to compare
 *
 * @return  1 if the decoded content is equal to b, else 0 (also if a.buf is NULL)
 */
int tfsjson_equal(tfsjson_string a, const char* b);

/** Compare two strings
 *
 * @param a  string to compare
 * @param b  string to compare
 *
 * @note similar to C strcmp function
 * @note a is compared as is, without decoding of escape sequences
 */
int tfsjson_strcmp_charp(tfsjson_string a, const char* b);

/** Compare two strings
 *
 * @param a  string to compare
 * @param b  string to compare
 * @param n  maximum number of characters to compare
 *
 * @note similar to C strncmp function
 * @note a is compared as is, without decoding of escape sequences
 */
int tfsjson_strncmp_charp(tfsjson_string a, const char* b, unsigned n);

/** Locate substring
 *
 * @param a  string to be scanned
 * @param b  substring to match
 *
 * @return  a starting from the substring, with buf set to NULL and len set to 0 if not found
 *
 * @note similar to C strstr function
 * @note a is scanned as is, without decoding of escape sequences
 */
tfsjson_string tfsjson_strstr_charp(tfsjson_string a, const char* b);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#ifdef __cplusplus
#include <string>

inline void tfsjson_decode_string(void* d, const char* buf, unsigned len) { ((std::string*)d)->append(buf, len); }

/** Convert encoded JSON block (name or value) to real content (encoded in UTF-8)
 *
 * @param s  string which will be appended with the decoded content
 * @param b  JSON content to decode
 */
inline void tfsjson_decode(std::string& s, const tfsjson_string& b) {
    if (b.flags & TFSJSON_ENCODED) {
        const std::string::size_type size = s.size();
        s.resize(size + b.len + 1);
        s.resize(size + tfsjson_decode_buffer(&s[size], b.len + 1, &b));
    }
    else if (b.len) {
        s.append(b.buf, b.len);
    }
}

/** Convert encoded JSON block (name or value) to real content (encoded in UTF-8)
 *
 * @param b  JSON content to decode
 * @return  decoded content
 */
inline std::string tfsjson_decode(const tfsjson_string& b) {
    if (b.len && !(b.flags & TFSJSON_ENCODED)) {
        return std::string(b.buf, b.len);
    }
    std::string s;
    tfsjson_decode(s, b);
    return s;
}

#endif /* __cplusplus */

#endif

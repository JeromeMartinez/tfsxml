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

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

/** -------------------------------------------------------------------------
        Splitting of the JSON content in blocks
------------------------------------------------------------------------- **/

/** Base structure for the parser
 *
 * @param buf  pointer to the buffer which has the data
 * @param len  length of the buffer
 * @param flags  private data, can change between versions of the library
 *
 * @note after init, priv should not be directly used, except for providing more data (see below)
 *
 * @note when a function returns 1 (need of more data), the bytes before priv->buf are no longer needed;
 *       provide a buffer containing the priv->len remaining bytes followed by the new bytes,
 *       update priv->buf and priv->len (and not priv->flags) accordingly, then call the same function again.
 *       Names and values previously provided point to the old buffer
 *
 * @note this is not a validator, some malformed contents are accepted.
 *       When malformed content is detected, functions return -1 and the parser no longer advances: what was already provided
 *       is valid, the loops of the caller end, and priv->buf is at the malformed place (n->buf is NULL with tfsjson_next).
 *       tfsjson_leave skips the end of the malformed element, for continuing with the following ones.
 *       A closing bracket always closes the current level, even if it is not the expected one (e.g. "[1}")
 *       or if it is after a comma (e.g. "[1,]")
 *
 * @note nesting depth is limited to 2047 entered levels, tfsjson_enter returns -1 for the next one (as if it was not possible to enter).
 *       It is then skipped by the next call, as any not entered element.
 *       A skip is also limited to 2047 levels, functions return -1 and the parser no longer advances for deeper content
 */
typedef struct tfsjson_string {
    const char* buf;
    unsigned    len;
    unsigned    flags;
} tfsjson_string;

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

/** Initialize the parser
 *
 * @param priv      pointer to a tfsjson_string dedicated instance, private use by the parser
 * @param buf       pointer to start of the buffer
 * @param len       length of the buffer
 * @param version   API version supported by the client, must be 0
 *
 * @return  0 if the parser is ready
 *          -1 if the content is not JSON or if the API version is not supported
 *          1 if need of more data (init must be called again, with the whole content)
 */
int tfsjson_init(tfsjson_string* priv, const void* buf, unsigned len, unsigned version);

/** Get next element (member of an object, item of an array, or the root value)
 *
 * @param priv  pointer to a tfsjson_string dedicated instance, private use by the parser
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
 *       so 1 is returned after the last root value, as more data may be available
 */
int tfsjson_next(tfsjson_string* priv, tfsjson_string* n);

/** Get value of an element
 *
 * @param priv  pointer to a tfsjson_string dedicated instance, private use by the parser
 * @param v  pointer to tfsjson_string instance receiving the value (without quotes if it is a string)
 *
 * @return  0 if a value is available for the current element
 *          -1 if no value is available for the current element
 *          1 if need of more data
 *
 * @note an object or an array has no value, tfsjson_enter can still be called
 * @note the end of a number is known only with the byte following it, so if the root value is a number
 *       it must be followed by e.g. a line feed
 */
int tfsjson_value(tfsjson_string* priv, tfsjson_string* v);

/** Enter in the element (object or array) in order to get sub-elements
 *
 * @param priv  pointer to a tfsjson_string dedicated instance, private use by the parser
 *
 * @return  0 if it is possible to enter in an element
 *          -1 if it is not possible to enter in an element (tfsjson_value can still be called)
 */
int tfsjson_enter(tfsjson_string* priv);

/** Leave the current parsed element (going to upper level)
 *
 * @param priv  pointer to a tfsjson_string dedicated instance, private use by the parser
 *
 * @return  0 if it is possible to leave an element
 *          -1 if it is not possible to leave an element
 *          1 if need of more data
 *
 * @note the current element is the one entered with tfsjson_enter, the rest of its content is skipped
 * @note must not be called after tfsjson_next returned -1, the element is already left
 */
int tfsjson_leave(tfsjson_string* priv);

/** Get the type of a value
 *
 * @param v  name provided by tfsjson_next or value provided by tfsjson_value
 *
 * @return  type of the corresponding value
 */
tfsjson_type_t tfsjson_type(const tfsjson_string* v);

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

/** -------------------------------------------------------------------------
        Helper functions related to tfsjson_string
------------------------------------------------------------------------- **/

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
inline void tfsjson_decode(std::string& s, const tfsjson_string& b) { tfsjson_decode(&s, &b, tfsjson_decode_string); }

/** Convert encoded JSON block (name or value) to real content (encoded in UTF-8)
 *
 * @param b  JSON content to decode
 * @return  decoded content
 */
inline std::string tfsjson_decode(const tfsjson_string& b) { std::string s; tfsjson_decode(&s, &b, tfsjson_decode_string); return s; }

#endif /* __cplusplus */

#endif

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
 * Tiny Fast Streamable XML parser
 *
 * No allocation, no copy: returned strings point to the buffer provided by
 * the caller. Encoded content (entities, CDATA) is decoded only on request.
 *
 * Streaming: when a function returns 1 (need of more data), priv->buf and
 * priv->len are the part of the buffer not yet consumed by the parser. The
 * caller provides a new buffer starting with this part followed by more data,
 * sets priv->buf and priv->len to the new buffer and its length (priv->flags
 * must not be modified) and calls the same function again. Strings returned
 * before point to the previous buffer.
 */

#ifndef TFSXML_H
#define TFSXML_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

/** -------------------------------------------------------------------------
        Splitting of the XML content in blocks
------------------------------------------------------------------------- **/

/** Parser
 *
 * @param buf    pointer to the part of the buffer not yet consumed by the parser
 * @param len    length of this part
 * @param flags, depth, checked  private data, can change between versions of the library
 *
 * @note use tfsxml_feed for providing more data
 */
typedef struct tfsxml_parser {
    const char* buf;
    unsigned    len;
    unsigned    flags;
    unsigned    depth;
    unsigned    checked;
} tfsxml_parser;

/** Part of the content (name, attribute value...), it points to the buffer of the caller
 *
 * @param buf    pointer to the content, not NUL terminated
 * @param len    length of the content
 * @param flags  private data, can change between versions of the library
 */
typedef struct tfsxml_string {
    const char* buf;
    unsigned    len;
    unsigned    flags;
} tfsxml_string;

/** Bit of tfsxml_string::flags, set if the content is not the same after decoding. If not set, buf and len are the decoded content */
#define TFSXML_ENCODED 1u

/** Type of what is provided by tfsxml_next */
typedef enum tfsxml_type_t {
    TFSXML_NONE        = 0,
    TFSXML_ELEMENT     = 1,
    TFSXML_COMMENT     = 2, /* <!-- text --> */
    TFSXML_INSTRUCTION = 3, /* <?target data?> */
    TFSXML_DECLARATION = 4  /* <!DOCTYPE ...> and other declarations */
} tfsxml_type_t;

/** Values returned by the functions of the parser */
#define TFSXML_OK    0  /* Done, the result is available */
#define TFSXML_END  -1  /* Not available: end of the current level, no more attribute, no value, malformed content... */
#define TFSXML_MORE  1  /* More data is needed, see tfsxml_feed and tfsxml_finish */

/** Initialize the parser
 *
 * @param priv      pointer to a tfsxml_parser dedicated instance, private use by the parser
 * @param buf       pointer to start of the buffer
 * @param len       length of the buffer
 * @param version   API version supported by the client
 *
 * @return  0 if the content may be XML (UTF-8 BOM and whitespaces are skipped, next byte is "<")
 *          -1 if the content is not XML or the version is not supported
 *          1 if need of more data: the buffer has only a BOM (maybe not complete) and whitespaces,
 *          init must be called again with the whole content
 */
int tfsxml_init(tfsxml_parser* priv, const void* buf, unsigned len, unsigned version);

/** Provide more data
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance
 * @param buf   pointer to the new buffer: the priv->len bytes not yet consumed (at priv->buf) followed by the new data
 * @param len   length of the new buffer (not consumed bytes included)
 *
 * @return  0 if the parser uses the new buffer
 *          -1 if the new buffer is shorter than what is not yet consumed (no change)
 *
 * @note to be used when a function returned 1, then the same function must be called again
 * @note strings previously provided still point to the old buffer
 */
int tfsxml_feed(tfsxml_parser* priv, const void* buf, unsigned len);

/** Indicate that there is no more data after the current buffer
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance
 *
 * @return  0 if the whole content is already parsed (only whitespaces may remain)
 *          1 if some content is not yet parsed or is not complete
 *
 * @note it can be called just after tfsxml_init if the buffer has the whole content, or later when the end of the data is known
 * @note then a function returns 1 only if the content is truncated:
 *       tfsxml_next returns -1 (with n->buf set to NULL) instead of 1 at the end of a complete content,
 *       tfsxml_text returns the text after the last element
 */
int tfsxml_finish(tfsxml_parser* priv);

/** Get next element or other content except an element value
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance, private use by the parser
 * @param n  pointer to tfsxml_string instance receiving the element name or other content
 *
 * @return  0 if an element is available at the current level
 *          -1 if no element is available at the current level
 *          1 if need of more data
 *
 * @note n receives the element name, or for other content the content between "<" and ">":
 *       "?target data?" for processing instructions,
 *       "!-- text --" for comments,
 *       "!DOCTYPE ..." for other declarations (with its internal subset if any).
 *       Text and CDATA sections are skipped (see tfsxml_text for getting them).
 *       Content of the previous element is skipped if it was not entered.
 * @note when -1 is returned at the end of the current element, n receives the name in the end tag
 */
int tfsxml_next(tfsxml_parser* priv, tfsxml_string* n);

/** Get the type of what is provided by tfsxml_next
 *
 * @param n  string filled by tfsxml_next when it returned 0
 *
 * @return  type of the corresponding content
 */
tfsxml_type_t tfsxml_type(const tfsxml_string* n);
#define TFSXML_TYPE_OFFSET 2 /* Place of the type in tfsxml_string::flags */
#ifndef tfsxml_type
    #define tfsxml_type(n) ((tfsxml_type_t)((n)->flags >> TFSXML_TYPE_OFFSET)) /* Without call */
#endif

/** Get the text before the next element or other content (mixed content)
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance, private use by the parser
 * @param v  pointer to tfsxml_string instance receiving the text
 *
 * @return  0 if text is available (may contain only whitespaces)
 *          -1 if no text is available (next is an element, other content or the end of the current element)
 *          1 if need of more data (also at the end of the buffer if there is text without markup after it)
 *
 * @note CDATA sections are part of the text, tfsxml_decode removes their markup
 * @note same position as tfsxml_next: content of the previous element is skipped if it was not entered,
 *       call it before tfsxml_next for getting the text before each element and before the end of the current element
 */
int tfsxml_text(tfsxml_parser* priv, tfsxml_string* v);

/** Get next attribute of an element
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance, private use by the parser
 * @param n  pointer to tfsxml_string instance receiving the attribute name
 * @param v  pointer to tfsxml_string instance receiving the attribute value
 *
 * @return  0 if an attribute is available for the current element
 *          -1 if no more attribute is available for the current element
 *          1 if need of more data
 *
 * @note available only just after tfsxml_next returned an element
 */
int tfsxml_attr(tfsxml_parser* priv, tfsxml_string* n, tfsxml_string* v);

/** Get next value of an element
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance, private use by the parser
 * @param v  pointer to tfsxml_string instance receiving the value
 *
 * @return  0 if a value is available for the current element
 *          -1 if no value is available for the current element
 *          1 if need of more data
 *
 * @note the value is the content until the first sub-element, comment or processing instruction
 *       (CDATA sections are included), the rest of the element content is skipped by the next call
 * @note the value is available as soon as its end is known, even if the end of the element is not yet in the buffer
 */
int tfsxml_value(tfsxml_parser* priv, tfsxml_string* v);

/** Enter in the element in order to get sub-elements
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance, private use by the parser
 *
 * @return  0 if it is possible to enter in an element
 *          -1 if it is not possible to enter in an element
 *          1 if need of more data
 *
 * @note at most 1023 levels can be entered, -1 is returned for the next one.
 *       It is then skipped by the next call, as any not entered element
 */
int tfsxml_enter(tfsxml_parser* priv);

/** Leave the current parsed element (going to upper level)
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance, private use by the parser
 *
 * @return  0 if it is possible to leave an element
 *          -1 if it is not possible to leave an element (no element is entered)
 *          1 if need of more data
 *
 * @note the current element is the one entered with tfsxml_enter, the rest of its content is skipped
 */
int tfsxml_leave(tfsxml_parser* priv);

/** -------------------------------------------------------------------------
        Handling the encoded XML block
------------------------------------------------------------------------- **/

/** Convert encoded XML block (attribute or value) to real content (encoded in UTF-8)
 *
 * @param s         opaque data transmitted to func
 * @param v         XML content to decode
 * @param func      append function that will receive blocks of decoded content
 *
 * @param func_s    string to append to
 * @param func_buf  decoded content
 * @param func_len  length of the decoded content
 *
 * @note predefined entities, character references and CDATA sections are decoded,
 *       other content (including invalid references, and CDATA sections in attribute values) is kept as is
 * @note see tfsxml_decode_string C++ function for an example of usage
 */
void tfsxml_decode(void* s, const tfsxml_string* v, void (*func)(void* func_s, const char* func_buf, unsigned func_len));

/** Convert encoded XML block (attribute or value) to real content (encoded in UTF-8) in a buffer
 *
 * @param buf   buffer receiving the decoded content followed by a NUL character
 * @param size  size of the buffer
 * @param v     XML content to decode
 *
 * @return  length of the whole decoded content (without the NUL character), the content is truncated if it is not lower than size
 *
 * @note the decoded content is never longer than the encoded one, a buffer of v->len + 1 bytes is always enough
 * @note the buffer must not be the parsed one
 */
unsigned tfsxml_decode_buffer(char* buf, unsigned size, const tfsxml_string* v);

/** -------------------------------------------------------------------------
        Conversion to numbers and booleans
------------------------------------------------------------------------- **/

/** Convert to an integer
 *
 * @param v       content to convert (attribute or value)
 * @param result  receives the value, not modified if the conversion is not possible
 *
 * @return  0 if the content is converted
 *          -1 if the content is not only an integer in base 10 (with optional sign and surrounding whitespaces) or if it is out of range
 *
 * @note "1.0" and "1e3" are not integers, see tfsxml_to_double
 */
int tfsxml_to_int64(const tfsxml_string* v, int64_t* result);
int tfsxml_to_uint64(const tfsxml_string* v, uint64_t* result);

/** Convert to a floating point number
 *
 * @param v       content to convert (attribute or value)
 * @param result  receives the nearest value, not modified if the conversion is not possible
 *
 * @return  0 if the content is converted
 *          -1 if the content is not only a number (with optional surrounding whitespaces) or if it is too big
 *
 * @note does not depend on the locale, the decimal separator is always "."
 * @note with TFSXML_NO_LIBC, the last digits may be different if the number has more than 15 digits or a big exponent
 */
int tfsxml_to_double(const tfsxml_string* v, double* result);

/** Convert to a boolean
 *
 * @param v       content to convert (attribute or value)
 * @param result  receives 1 ("true" or "1") or 0 ("false" or "0"), not modified if the conversion is not possible
 *
 * @return  0 if the content is converted
 *          -1 if the content is not a boolean
 */
int tfsxml_to_bool(const tfsxml_string* v, int* result);

/** -------------------------------------------------------------------------
        Helper functions related to tfsxml_string
------------------------------------------------------------------------- **/

/** Test if a content is equal to a string
 *
 * @param a  content to compare, it is decoded if needed
 * @param b  string to compare
 *
 * @return  1 if the decoded content is equal to b, else 0 (also if a.buf is NULL)
 */
int tfsxml_equal(tfsxml_string a, const char* b);

/** Compare two strings
 *
 * @param a  string to compare
 * @param b  string to compare
 *
 * @note similar to C strcmp function
 */
int tfsxml_strcmp_charp(tfsxml_string a, const char* b);

/** Compare two strings
 *
 * @param a  string to compare
 * @param b  string to compare
 * @param n  maximum number of characters to compare
 *
 * @note similar to C strncmp function
 */
int tfsxml_strncmp_charp(tfsxml_string a, const char* b, unsigned n);

/** Locate substring
 *
 * @param a  string to be scanned
 * @param b  substring to match
 *
 * @return  a from the first occurrence of b, or a string with NULL buf and 0 len if b is not found
 *
 * @note similar to C strstr function
 */
tfsxml_string tfsxml_strstr_charp(tfsxml_string a, const char* b);

/** -------------------------------------------------------------------------
        Helper functions related to namespaces in names
------------------------------------------------------------------------- **/

/** Local name of an element or attribute name (name without namespace prefix)
 *
 * @param a  name (e.g. "dc:title")
 *
 * @return  part of a after the last ":" (e.g. "title"), or a if there is no ":"
 */
tfsxml_string tfsxml_local_name(tfsxml_string a);

/** Namespace prefix of an element or attribute name
 *
 * @param a  name (e.g. "dc:title")
 *
 * @return  part of a before the last ":" (e.g. "dc", empty for ":title"),
 *          or a string with NULL buf and 0 len if there is no ":"
 */
tfsxml_string tfsxml_prefix(tfsxml_string a);

/** Compare the local name of a name with a string
 *
 * @param a  name (e.g. "dc:title" or "title")
 * @param b  local name (e.g. "title")
 *
 * @note similar to C strcmp function, with the local name of a (see tfsxml_local_name)
 */
int tfsxml_strcmp_local_charp(tfsxml_string a, const char* b);

/** Compare the namespace prefix of a name with a string
 *
 * @param a  name (e.g. "dc:title")
 * @param b  namespace prefix without ":" (e.g. "dc"), "" for a name without prefix
 *
 * @note similar to C strcmp function, with the prefix of a (see tfsxml_prefix)
 * @note the prefix is compared, not the namespace URI it is bound to (namespaces are not processed)
 */
int tfsxml_strcmp_prefix_charp(tfsxml_string a, const char* b);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#ifdef __cplusplus
#include <string>

inline void tfsxml_decode_string(void* d, const char* buf, unsigned len) { ((std::string*)d)->append(buf, len); }

/** Convert encoded XML block (attribute or value) to real content (encoded in UTF-8)
 *
 * @param s  string which will be appended with the decoded content
 * @param b  XML content to decode
 */
inline void tfsxml_decode(std::string& s, const tfsxml_string& b) {
    if (b.flags & TFSXML_ENCODED) {
        const std::string::size_type size = s.size();
        s.resize(size + b.len + 1);
        s.resize(size + tfsxml_decode_buffer(&s[size], b.len + 1, &b));
    }
    else if (b.len) {
        s.append(b.buf, b.len);
    }
}

/** Convert encoded XML block (attribute or value) to real content (encoded in UTF-8)
 *
 * @param b  XML content to decode
 * @return  decoded content
 */
inline std::string tfsxml_decode(const tfsxml_string& b) {
    if (b.len && !(b.flags & TFSXML_ENCODED)) {
        return std::string(b.buf, b.len);
    }
    std::string s;
    tfsxml_decode(s, b);
    return s;
}

#endif /* __cplusplus */

#endif

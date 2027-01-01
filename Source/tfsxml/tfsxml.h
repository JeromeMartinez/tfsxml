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
 *
 * C++11 or later: the same parser is also available as loops, see the end of
 * this file.
 */

#ifndef TFSXML_H
#define TFSXML_H

/* 64-bit integers: <stdint.h> is in the language only since C99 and C++11, else they are the ones of the compiler */
#if (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L) \
    || (defined(__cplusplus) && __cplusplus >= 201103L) || (defined(_MSVC_LANG) && _MSVC_LANG >= 201103L)
    #include <stdint.h>
    typedef int64_t tfsxml_int64;
    typedef uint64_t tfsxml_uint64;
#elif defined(__UINT64_TYPE__) /* GCC and Clang, same type as uint64_t */
    __extension__ typedef __INT64_TYPE__ tfsxml_int64;
    __extension__ typedef __UINT64_TYPE__ tfsxml_uint64;
#elif defined(__GNUC__) || defined(__clang__)
    __extension__ typedef long long tfsxml_int64;
    __extension__ typedef unsigned long long tfsxml_uint64;
#elif defined(_MSC_VER) || defined(__BORLANDC__)
    typedef __int64 tfsxml_int64;
    typedef unsigned __int64 tfsxml_uint64;
#else
    #error "No 64-bit integer type available"
#endif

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
    const char*   buf;
    unsigned      flags;    /* Here because ARM64 writes 2 consecutive pointers or lengths at once: the next function would wait for len when it reads buf */
    unsigned      depth;
    tfsxml_uint64 len;
    tfsxml_uint64 checked;
} tfsxml_parser;

/** Part of the content (name, attribute value...), it points to the buffer of the caller
 *
 * @param buf    pointer to the content, not NUL terminated
 * @param len    length of the content
 * @param flags  private data, can change between versions of the library
 */
typedef struct tfsxml_string {
    const char*   buf;
    tfsxml_uint64 len;
    tfsxml_uint64 flags;    /* 64 bits although it is small: a copy of the string is slow if only a part of the last 8 bytes was just written */
} tfsxml_string;

/** Bits of tfsxml_string::flags, one of them is set if the content is not the same after decoding. If none is set, buf and len are the decoded content */
#define TFSXML_ENCODED 3u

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
 *          -1 if the content is not XML, the version is not supported or a 32-bit program provides a length of 4 GiB or more
 *          1 if need of more data: the buffer has only a BOM (maybe not complete) and whitespaces,
 *          init must be called again with the whole content
 */
int tfsxml_init(tfsxml_parser* priv, const void* buf, tfsxml_uint64 len, unsigned version);

/** Provide more data
 *
 * @param priv  pointer to a tfsxml_parser dedicated instance
 * @param buf   pointer to the new buffer: the priv->len bytes not yet consumed (at priv->buf) followed by the new data
 * @param len   length of the new buffer (not consumed bytes included)
 *
 * @return  0 if the parser uses the new buffer
 *          -1 if the new buffer is shorter than what is not yet consumed, or if a 32-bit program provides a length of 4 GiB or more (no change)
 *
 * @note to be used when a function returned 1, then the same function must be called again
 * @note strings previously provided still point to the old buffer
 */
int tfsxml_feed(tfsxml_parser* priv, const void* buf, tfsxml_uint64 len);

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
    #define tfsxml_type(n) ((tfsxml_type_t)((unsigned)(n)->flags >> TFSXML_TYPE_OFFSET)) /* Without call */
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
 * @param func_len  length of the decoded content (at most 1 GiB, a longer one is provided in several blocks)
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
 * @note the decoded content is never longer than the encoded one, a buffer of v->len + 1 bytes is always enough (a bit faster with v->len + 64 bytes)
 * @note the bytes of the buffer after the NUL character may be modified
 * @note the buffer must not be the parsed one
 */
tfsxml_uint64 tfsxml_decode_buffer(char* buf, tfsxml_uint64 size, const tfsxml_string* v);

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
 * @note with references or CDATA sections, this function and the next ones accept at most 64 characters, surrounding whitespaces excluded
 */
int tfsxml_to_int64(const tfsxml_string* v, tfsxml_int64* result);
int tfsxml_to_uint64(const tfsxml_string* v, tfsxml_uint64* result);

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
int tfsxml_strncmp_charp(tfsxml_string a, const char* b, tfsxml_uint64 n);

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

inline void tfsxml_decode_string(void* d, const char* buf, unsigned len) { static_cast<std::string*>(d)->append(buf, len); }

/* Decoded content at this place of s, which is cut after it. There is no filling with zeros before the decoding with C++23 */
inline void tfsxml_decode_at(std::string& s, std::string::size_type place, const tfsxml_string& b) {
    const std::string::size_type size = static_cast<std::string::size_type>(b.len) + 1;
#ifdef __cpp_lib_string_resize_and_overwrite
    s.resize_and_overwrite(place + size, [&](char* buf, std::string::size_type) { return place + static_cast<std::string::size_type>(tfsxml_decode_buffer(buf + place, size, &b)); });
#else
    s.resize(place + size);
    s.resize(place + static_cast<std::string::size_type>(tfsxml_decode_buffer(&s[place], size, &b)));
#endif
}

/** Convert encoded XML block (attribute or value) to real content (encoded in UTF-8)
 *
 * @param s  string which will be appended with the decoded content
 * @param b  XML content to decode
 */
inline void tfsxml_decode(std::string& s, const tfsxml_string& b) {
    if (b.flags & TFSXML_ENCODED) {
        tfsxml_decode_at(s, s.size(), b);
    }
    else if (b.len) {
        s.append(b.buf, static_cast<std::string::size_type>(b.len));
    }
}

/** Convert encoded XML block (attribute or value) to real content (encoded in UTF-8)
 *
 * @param b  XML content to decode
 * @return  decoded content
 */
inline std::string tfsxml_decode(const tfsxml_string& b) {
    if (b.len && !(b.flags & TFSXML_ENCODED)) {
        return std::string(b.buf, static_cast<std::string::size_type>(b.len));
    }
    std::string s;
    tfsxml_decode(s, b);
    return s;
}

#if __cplusplus >= 201103L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201103L)

/** -------------------------------------------------------------------------
        C++11: the XML content as loops
------------------------------------------------------------------------- **/

/*
 * No allocation except in str(), and in view() for a long content to decode
 *
 * tfsxml::document doc(buf, len);
 * for (auto library : doc) {
 *     for (auto book : library) {
 *         if (book.name() != "book") {
 *             continue;
 *         }
 *         for (auto a : book.attributes()) {
 *             if (a.name == "id") {
 *                 id = a.value.get<int>();
 *             }
 *         }
 *         for (auto field : book) {
 *             if (field.name() == "title") {
 *                 title = field.value().str();
 *             }
 *         }
 *     }
 * }
 * if (!doc.is_complete()) {
 *     // Truncated
 * }
 *
 * The content is parsed only once, during the loops: an element can be used only until the next one is requested,
 * its functions return nothing after that. What is not read is skipped, it is possible to use break, continue or return
 * at any place of the loops.
 * The buffer must be kept as long as the document and the strings are used.
 */

#include <cstddef>
#include <cstring>
#include <iterator>
#include <limits>
#include <type_traits>
#if __cplusplus >= 201703L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L)
    #include <string_view>
#endif

namespace tfsxml
{

#if __cplusplus >= 201703L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L)
typedef std::string_view string_view;
#else
/** Replacement of std::string_view before C++17, with only the most used functions */
class string_view {
public:
    typedef char        value_type;
    typedef std::size_t size_type;
    typedef const char* const_iterator;

    string_view() : b(nullptr), l(0) {}
    string_view(const char* s, std::size_t size) : b(s), l(size) {}
    string_view(const char* s) : b(s), l(std::strlen(s)) {}
    string_view(const std::string& s) : b(s.data()), l(s.size()) {}

    const char* data() const { return b; }
    std::size_t size() const { return l; }
    std::size_t length() const { return l; }
    bool empty() const { return !l; }
    const char* begin() const { return b; }
    const char* end() const { return b + l; }
    const char& operator[](std::size_t i) const { return b[i]; }

    /** A copy, explicit as with std::string_view */
    explicit operator std::string() const { return l ? std::string(b, l) : std::string(); }

    friend bool operator==(string_view v1, string_view v2) { return v1.l == v2.l && (!v1.l || !std::memcmp(v1.b, v2.b, v1.l)); }
    friend bool operator!=(string_view v1, string_view v2) { return !(v1 == v2); }

private:
    const char* b;
    std::size_t l;
};
#endif

/** Memory where string::view() decodes, to keep for all the calls. There is no allocation up to 256 bytes
 *
 * It is faster than a std::string, which is filled with zeros before the decoding
 */
class buffer {
public:
    buffer() : memory(local), capacity(sizeof(local)) {}
    ~buffer() { release(); }
    buffer(const buffer&) = delete;
    buffer& operator=(const buffer&) = delete;

    /** Memory of at least this size, not initialized (the previous content is lost if it was too small) */
    char* reserve(std::size_t size) {
        if (size > capacity) {
            grow(size > capacity * 2 ? size : capacity * 2);
        }
        return memory;
    }

private:
    void grow(std::size_t size) {
        char* const larger = new char[size];
        release();
        memory = larger;
        capacity = size;
    }
    void release() {
        if (memory != local) {
            delete[] memory;
        }
    }

    char*       memory;
    std::size_t capacity;
    char        local[256 + 64];
};

/** Part of the content, not decoded, it can be provided to the C functions */
class string : public tfsxml_string {
public:
    string() : tfsxml_string() {}
    /* Not the default copy: a trivial one is done in registers with a read of len and flags at once just after they are written
     * one by one, which is slow */
    string(const tfsxml_string& s) { set(s); }
    string(const string& s) : tfsxml_string() { set(s); }
    string& operator=(const string& s) { set(s); return *this; }

    /** true if there is a content, even if it is empty */
    explicit operator bool() const { return buf != nullptr; }

    /** Comparison of the decoded content, without allocation */
    bool operator==(const char* s) const { return is_encoded() ? tfsxml_equal(*this, s) != 0 : is_same(s, std::strlen(s)); }
    bool operator!=(const char* s) const { return !(*this == s); }
    bool operator==(const std::string& s) const { return *this == string_view(s.data(), s.size()); }
    bool operator!=(const std::string& s) const { return !(*this == s); }
    bool operator==(const string_view& s) const { return is_encoded() ? is_same_decoded(s) : is_same(s.data(), s.size()); }
    bool operator!=(const string_view& s) const { return !(*this == s); }

    /** true if the content is not the same after decoding (escaped characters...) */
    bool is_encoded() const { return (flags & TFSXML_ENCODED) != 0; }

    /** Decoded content, without copy if there is nothing to decode (most of cases), else decoded in the provided buffer
     *
     * The result can be used as long as the content is kept and the buffer is not used again, it is not NUL terminated.
     * Another type can be requested, if it can be constructed from a pointer and a size: view<other_view>(decoded)
     */
    template<typename View = string_view>
    View view(buffer& decoded) const {
        if (!is_encoded()) {
            return View(buf, static_cast<std::size_t>(len));
        }
        char* const s = decoded.reserve(static_cast<std::size_t>(len) + 64); /* tfsxml_decode_buffer() is faster with 64 bytes after the content */
        const tfsxml_uint64 size = tfsxml_decode_buffer(s, len + 64, this);
        return View(s, static_cast<std::size_t>(size));
    }

    /** Same with a std::string, slower */
    template<typename View = string_view>
    View view(std::string& decoded) const {
        if (!is_encoded()) {
            return View(buf, static_cast<std::size_t>(len));
        }
        tfsxml_decode_at(decoded, 0, *this);
        return View(decoded.data(), decoded.size());
    }
    template<typename View = string_view, typename Temporary>
    View view(const Temporary&&) const = delete; /* The decoded content would not be kept */

    /** Decoded content, as a copy */
    std::string str() const { return tfsxml_decode(*this); }

    /** Content as is, without decoding */
    template<typename View = string_view>
    View raw() const { return View(buf, static_cast<std::size_t>(len)); }

    /** Convert to an integer, a floating point number or a boolean
     *
     * @return  false if the content can not be converted to this type (value is then not modified)
     */
    template<typename T>
    bool to(T& value) const { return convert(value, kind<T>()); }

    /** Same, with the value to return if the content can not be converted */
    template<typename T>
    T get(T default_value = T{}) const { to(default_value); return default_value; }

private:
    void set(const tfsxml_string& s) { buf = s.buf; len = s.len; flags = s.flags; }

    bool is_same(const char* s, std::size_t size) const { return len == size && (size ? !std::memcmp(buf, s, size) : buf != nullptr); }

    /* Comparison during the decoding, s is what is not yet compared */
    struct comparison {
        string_view s;
        bool        is_same;
    };
    static void compare(void* p, const char* decoded, unsigned decoded_len) {
        comparison& c = *static_cast<comparison*>(p);
        c.is_same = c.is_same && decoded_len <= c.s.size() && string_view(c.s.data(), decoded_len) == string_view(decoded, decoded_len);
        if (c.is_same) {
            c.s = string_view(c.s.data() + decoded_len, c.s.size() - decoded_len);
        }
    }
    bool is_same_decoded(const string_view& s) const {
        comparison c = {s, true};
        tfsxml_decode(&c, this, compare);
        return c.is_same && c.s.empty();
    }

    enum { is_bool, is_signed, is_unsigned, is_float };
    template<typename T>
    struct kind : std::integral_constant<int, std::is_same<T, bool>::value ? is_bool
        : std::is_floating_point<T>::value ? is_float : std::is_signed<T>::value ? is_signed : is_unsigned> {
        static_assert(std::is_arithmetic<T>::value, "only numbers and booleans, use str() for a string");
    };

    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_bool>) const {
        int result;
        if (tfsxml_to_bool(this, &result)) {
            return false;
        }
        value = result != 0;
        return true;
    }
    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_signed>) const {
        tfsxml_int64 result;
        if (tfsxml_to_int64(this, &result) || result < (std::numeric_limits<T>::min)() || result > (std::numeric_limits<T>::max)()) {
            return false;
        }
        value = static_cast<T>(result);
        return true;
    }
    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_unsigned>) const {
        tfsxml_uint64 result;
        if (tfsxml_to_uint64(this, &result) || result > (std::numeric_limits<T>::max)()) {
            return false;
        }
        value = static_cast<T>(result);
        return true;
    }
    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_float>) const {
        /* A value a bit higher than the maximum is rounded to it, e.g. "3.4028235e38", the usual text for the maximum of float */
        const T max = (std::numeric_limits<T>::max)();
        const double half_digit = static_cast<double>(std::numeric_limits<T>::epsilon() / 4);
        double result;
        if (tfsxml_to_double(this, &result) || result > max * (1 + half_digit) || result < -max * (1 + half_digit)) {
            return false;
        }
        value = result > max ? max : result < -max ? -max : static_cast<T>(result);
        return true;
    }
};

class document;
class iterator;

struct attribute {
    string name;
    string value;
};

/** Iterator on the attributes of an element */
class attribute_iterator {
public:
    typedef std::input_iterator_tag iterator_category;
    typedef attribute               value_type;
    typedef std::ptrdiff_t          difference_type;
    typedef const attribute*        pointer;
    typedef const attribute&        reference;

    attribute_iterator() : doc(nullptr), id(0) {}
    attribute_iterator(document* doc_, unsigned id_) : doc(doc_), id(id_) { ++*this; }

    reference operator*() const { return a; }
    pointer operator->() const { return &a; }
    inline attribute_iterator& operator++();
    bool operator==(const attribute_iterator& i) const { return doc == i.doc; } /* Only for comparison with the end */
    bool operator!=(const attribute_iterator& i) const { return doc != i.doc; }

private:
    document* doc;
    unsigned  id;
    attribute a;
};

class attribute_range {
public:
    attribute_range(document* doc_, unsigned id_) : doc(doc_), id(id_) {}
    inline attribute_iterator begin() const;
    attribute_iterator end() const { return attribute_iterator(); }

private:
    document* doc;
    unsigned  id;
};

/** Element provided by a loop on a document or on an element. A loop on an element provides its sub-elements */
class element {
public:
    element() : doc(nullptr), id(0) {}

    /** Name of the element, or content of a comment, processing instruction or declaration (see tfsxml_next and type()) */
    const string& name() const { return n; }
    tfsxml_type_t type() const { return static_cast<tfsxml_type_t>(static_cast<unsigned>(n.flags) >> TFSXML_TYPE_OFFSET); }

    /** Value, without content (see string::operator bool) if the element has no content ("<a/>") or if already read */
    inline string value() const;

    /** Attributes, they can be read only once and before the value or the sub-elements */
    attribute_range attributes() const { return attribute_range(doc, id); }

    /** Sub-elements, they can be read only once */
    inline iterator begin() const;
    inline iterator end() const;

private:
    friend class iterator;
    document* doc;
    unsigned  id; /* The parser is on this element if it is the same as the one of the document */
    string    n;
};

/** Iterator on elements having the same parent, or on the root ones */
class iterator {
public:
    typedef std::input_iterator_tag iterator_category;
    typedef element                 value_type;
    typedef std::ptrdiff_t          difference_type;
    typedef const element*          pointer;
    typedef const element&          reference;

    iterator() : level(0) {}
    inline iterator(document* doc, unsigned level);

    reference operator*() const { return e; }
    pointer operator->() const { return &e; }
    inline iterator& operator++();
    bool operator==(const iterator& i) const { return e.doc == i.e.doc; } /* Only for comparison with the end */
    bool operator!=(const iterator& i) const { return e.doc != i.e.doc; }

private:
    unsigned level;
    element  e;
};

/** Document, a loop on it provides the root element, and the comments and other content around it */
class document {
public:
    document(const void* data, std::size_t size) { init(data, size); }
    explicit document(const std::string& s) { init(s.data(), s.size()); }
    document(const std::string&&) = delete; /* The content would not be kept */
    document(const document&) = delete;
    document& operator=(const document&) = delete;

    /** false if the content is not XML */
    explicit operator bool() const { return !init_result; }

    /** true if the whole content was parsed, false if it is truncated or if the loop on the document was not done until its end */
    bool is_complete() { return !init_result && !tfsxml_finish(&p); }

    iterator begin() { return init_result ? iterator() : iterator(this, p.depth); }
    iterator end() { return iterator(); }

    /** Access to the parser, for using the C functions */
    tfsxml_parser* parser() { return &p; }

private:
    friend class element;
    friend class iterator;
    friend class attribute_iterator;
    friend class attribute_range;

    void init(const void* data, std::size_t size) {
        id = 0;
        init_result = tfsxml_init(&p, data, size, 0);
        if (!init_result) {
            tfsxml_finish(&p);
        }
    }

    /* Next element at a level, the deeper ones are left */
    bool next(unsigned level, string& n) {
        id++;
        if (p.depth != level && !leave(level)) {
            return false;
        }
        return !tfsxml_next(&p, &n);
    }

    /* Leave the levels deeper than level, false if it is not possible or if this level is already left */
    bool leave(unsigned level) {
        while (p.depth > level) {
            if (tfsxml_leave(&p)) {
                return false;
            }
        }
        return p.depth == level;
    }

    tfsxml_parser p;
    unsigned      id; /* Current element */
    int           init_result;
};

inline string element::value() const {
    string v;
    if (doc && doc->id == id && tfsxml_value(&doc->p, &v)) {
        v = string();
    }
    return v;
}

inline iterator element::begin() const {
    if (!doc || doc->id != id || tfsxml_enter(&doc->p)) {
        return iterator();
    }
    return iterator(doc, doc->p.depth);
}

inline iterator element::end() const { return iterator(); }

inline iterator::iterator(document* doc, unsigned level_) : level(level_) {
    e.doc = doc;
    ++*this;
}

inline iterator& iterator::operator++() {
    document* doc = e.doc;
    if (doc->next(level, e.n)) {
        e.id = doc->id;
    }
    else {
        e.doc = nullptr;
    }
    return *this;
}

/* Most usual case first: no attribute before the end of the start tag */
inline attribute_iterator attribute_range::begin() const { return doc && (!doc->p.len || *doc->p.buf != '>') ? attribute_iterator(doc, id) : attribute_iterator(); }

inline attribute_iterator& attribute_iterator::operator++() {
    if (doc->id != id || tfsxml_attr(&doc->p, &a.name, &a.value)) {
        doc = nullptr;
    }
    return *this;
}

} /* namespace */

#endif /* C++11 */

#endif /* __cplusplus */

#endif

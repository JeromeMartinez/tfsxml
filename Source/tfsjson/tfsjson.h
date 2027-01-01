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
 *
 * C++11 or later: the same parser is also available as loops, see the end of
 * this file.
 */

#ifndef TFSJSON_H
#define TFSJSON_H

/* 64-bit integers: <stdint.h> is in the language only since C99 and C++11, else they are the ones of the compiler */
#if (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L) \
    || (defined(__cplusplus) && __cplusplus >= 201103L) || (defined(_MSVC_LANG) && _MSVC_LANG >= 201103L)
    #include <stdint.h>
    typedef int64_t tfsjson_int64;
    typedef uint64_t tfsjson_uint64;
#elif defined(__UINT64_TYPE__) /* GCC and Clang, same type as uint64_t */
    __extension__ typedef __INT64_TYPE__ tfsjson_int64;
    __extension__ typedef __UINT64_TYPE__ tfsjson_uint64;
#elif defined(__GNUC__) || defined(__clang__)
    __extension__ typedef long long tfsjson_int64;
    __extension__ typedef unsigned long long tfsjson_uint64;
#elif defined(_MSC_VER) || defined(__BORLANDC__)
    typedef __int64 tfsjson_int64;
    typedef unsigned __int64 tfsjson_uint64;
#else
    #error "No 64-bit integer type available"
#endif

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
 * @param flags, depth, known, after, types, strings  private data, can change between versions of the library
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
    const char*    buf;
    unsigned       flags;   /* Here because ARM64 writes 2 consecutive pointers or lengths at once: the next function would wait for len when it reads buf */
    unsigned       depth;
    tfsjson_uint64 len;
    tfsjson_uint64 known;
    tfsjson_uint64 after;
    unsigned       types;
    unsigned       strings;
} tfsjson_parser;

/** Part of the content (name, value), it points to the buffer of the caller
 *
 * @param buf    pointer to the content, not NUL terminated
 * @param len    length of the content
 * @param flags  private data, can change between versions of the library
 */
typedef struct tfsjson_string {
    const char*    buf;
    tfsjson_uint64 len;
    unsigned       flags;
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
 *          -1 if the content is not JSON, the API version is not supported or a 32-bit program provides a length of 4 GiB or more
 *          1 if need of more data (init must be called again, with the whole content)
 */
int tfsjson_init(tfsjson_parser* priv, const void* buf, tfsjson_uint64 len, unsigned version);

/** Provide more data
 *
 * @param priv  pointer to a tfsjson_parser dedicated instance
 * @param buf   pointer to the new buffer: the priv->len bytes not yet consumed (at priv->buf) followed by the new data
 * @param len   length of the new buffer (not consumed bytes included)
 *
 * @return  0 if the parser uses the new buffer
 *          -1 if the new buffer is shorter than what is not yet consumed, or if a 32-bit program provides a length of 4 GiB or more (no change)
 *
 * @note to be used when a function returned 1, then the same function must be called again
 * @note strings previously provided still point to the old buffer
 */
int tfsjson_feed(tfsjson_parser* priv, const void* buf, tfsjson_uint64 len);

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
 * @param func_len  length of the decoded content (at most 1 GiB, a longer one is provided in several blocks)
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
 * @note the decoded content is never longer than the encoded one, a buffer of v->len + 1 bytes is always enough (a bit faster with v->len + 64 bytes)
 * @note the bytes of the buffer after the NUL character may be modified
 * @note the buffer must not be the parsed one
 */
tfsjson_uint64 tfsjson_decode_buffer(char* buf, tfsjson_uint64 size, const tfsjson_string* v);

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
 * @note with escape sequences, this function and the next ones accept at most 64 characters, surrounding whitespaces excluded
 */
int tfsjson_to_int64(const tfsjson_string* v, tfsjson_int64* result);
int tfsjson_to_uint64(const tfsjson_string* v, tfsjson_uint64* result);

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
int tfsjson_strncmp_charp(tfsjson_string a, const char* b, tfsjson_uint64 n);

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

inline void tfsjson_decode_string(void* d, const char* buf, unsigned len) { static_cast<std::string*>(d)->append(buf, len); }

/* Decoded content at this place of s, which is cut after it. There is no filling with zeros before the decoding with C++23 */
inline void tfsjson_decode_at(std::string& s, std::string::size_type place, const tfsjson_string& b) {
    const std::string::size_type size = static_cast<std::string::size_type>(b.len) + 1;
#ifdef __cpp_lib_string_resize_and_overwrite
    s.resize_and_overwrite(place + size, [&](char* buf, std::string::size_type) { return place + static_cast<std::string::size_type>(tfsjson_decode_buffer(buf + place, size, &b)); });
#else
    s.resize(place + size);
    s.resize(place + static_cast<std::string::size_type>(tfsjson_decode_buffer(&s[place], size, &b)));
#endif
}

/** Convert encoded JSON block (name or value) to real content (encoded in UTF-8)
 *
 * @param s  string which will be appended with the decoded content
 * @param b  JSON content to decode
 */
inline void tfsjson_decode(std::string& s, const tfsjson_string& b) {
    if (b.flags & TFSJSON_ENCODED) {
        tfsjson_decode_at(s, s.size(), b);
    }
    else if (b.len) {
        s.append(b.buf, static_cast<std::string::size_type>(b.len));
    }
}

/** Convert encoded JSON block (name or value) to real content (encoded in UTF-8)
 *
 * @param b  JSON content to decode
 * @return  decoded content
 */
inline std::string tfsjson_decode(const tfsjson_string& b) {
    if (b.len && !(b.flags & TFSJSON_ENCODED)) {
        return std::string(b.buf, static_cast<std::string::size_type>(b.len));
    }
    std::string s;
    tfsjson_decode(s, b);
    return s;
}

#if __cplusplus >= 201103L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201103L)

/** -------------------------------------------------------------------------
        C++11: the JSON content as loops
------------------------------------------------------------------------- **/

/*
 * No allocation except in str(), and in view() for a long content to decode
 *
 * tfsjson::document doc(buf, len);
 * for (auto root : doc) {
 *     for (auto books : root) {
 *         if (books.name() != "books") {
 *             continue;
 *         }
 *         for (auto book : books) {
 *             for (auto field : book) {
 *                 if (field.name() == "id") {
 *                     id = field.value().get<int>();
 *                 }
 *                 else if (field.name() == "title") {
 *                     title = field.value().str();
 *                 }
 *             }
 *         }
 *     }
 * }
 * if (!doc.is_complete()) {
 *     // Truncated or malformed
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

/* The most usual case has no jump */
#if defined(__GNUC__)
    #define TFSJSON_LIKELY(x) __builtin_expect(!!(x), 1)
#else
    #define TFSJSON_LIKELY(x) (x)
#endif

namespace tfsjson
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
class string : public tfsjson_string {
public:
    string() : tfsjson_string() {}
    /* Not the default copy: a trivial one is done in registers with a read of len and flags at once just after they are written
     * one by one, which is slow */
    string(const tfsjson_string& s) { set(s); }
    string(const string& s) : tfsjson_string() { set(s); }
    string& operator=(const string& s) { set(s); return *this; }

    /** true if there is a content, even if it is empty */
    explicit operator bool() const { return buf != nullptr; }

    /** Comparison of the decoded content, without allocation */
    bool operator==(const char* s) const { return is_encoded() ? tfsjson_equal(*this, s) != 0 : is_same(s, std::strlen(s)); }
    bool operator!=(const char* s) const { return !(*this == s); }
    bool operator==(const std::string& s) const { return *this == string_view(s.data(), s.size()); }
    bool operator!=(const std::string& s) const { return !(*this == s); }
    bool operator==(const string_view& s) const { return is_encoded() ? is_same_decoded(s) : is_same(s.data(), s.size()); }
    bool operator!=(const string_view& s) const { return !(*this == s); }

    /** true if the content is not the same after decoding (escaped characters...) */
    bool is_encoded() const { return (flags & TFSJSON_ENCODED) != 0; }

    /** Decoded content, without copy if there is nothing to decode (most of cases), else decoded in the provided buffer
     *
     * The result can be used as long as the content is kept and the buffer is not used again, it is not NUL terminated.
     * Another type can be requested, if it can be constructed from a pointer and a size: view<other_view>(decoded)
     */
    template<typename View = string_view>
    View view(buffer& decoded) const {
        if (TFSJSON_LIKELY(!is_encoded())) {
            return View(buf, static_cast<std::size_t>(len));
        }
        char* const s = decoded.reserve(static_cast<std::size_t>(len) + 64); /* tfsjson_decode_buffer() is faster with 64 bytes after the content */
        const tfsjson_uint64 size = tfsjson_decode_buffer(s, len + 64, this);
        return View(s, static_cast<std::size_t>(size));
    }

    /** Same with a std::string, slower */
    template<typename View = string_view>
    View view(std::string& decoded) const {
        if (TFSJSON_LIKELY(!is_encoded())) {
            return View(buf, static_cast<std::size_t>(len));
        }
        tfsjson_decode_at(decoded, 0, *this);
        return View(decoded.data(), decoded.size());
    }
    template<typename View = string_view, typename Temporary>
    View view(const Temporary&&) const = delete; /* The decoded content would not be kept */

    /** Decoded content, as a copy */
    std::string str() const { return tfsjson_decode(*this); }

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
    void set(const tfsjson_string& s) { buf = s.buf; len = s.len; flags = s.flags; }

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
        tfsjson_decode(&c, this, compare);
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
        if (tfsjson_to_bool(this, &result)) {
            return false;
        }
        value = result != 0;
        return true;
    }
    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_signed>) const {
        tfsjson_int64 result;
        if (tfsjson_to_int64(this, &result) || result < (std::numeric_limits<T>::min)() || result > (std::numeric_limits<T>::max)()) {
            return false;
        }
        value = static_cast<T>(result);
        return true;
    }
    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_unsigned>) const {
        tfsjson_uint64 result;
        if (tfsjson_to_uint64(this, &result) || result > (std::numeric_limits<T>::max)()) {
            return false;
        }
        value = static_cast<T>(result);
        return true;
    }
    bool convert(double& value, std::integral_constant<int, is_float>) const { return !tfsjson_to_double(this, &value); }
    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_float>) const {
        /* A value a bit higher than the maximum is rounded to it, e.g. "3.4028235e38", the usual text for the maximum of float */
        const T max = (std::numeric_limits<T>::max)();
        const double half_digit = static_cast<double>(std::numeric_limits<T>::epsilon() / 4);
        double result;
        if (tfsjson_to_double(this, &result) || result > max * (1 + half_digit) || result < -max * (1 + half_digit)) {
            return false;
        }
        value = result > max ? max : result < -max ? -max : static_cast<T>(result);
        return true;
    }
};

class document;
class iterator;

/** Element provided by a loop on a document or on an element. A loop on an element provides its sub-elements */
class element {
public:
    element() : doc(nullptr), position(nullptr) {}

    /** Name, without content (see string::operator bool) if it is not a member of an object */
    const string& name() const { return n; }
    tfsjson_type_t type() const { return static_cast<tfsjson_type_t>((n.flags >> TFSJSON_TYPE_OFFSET) & TFSJSON_TYPE_MASK); }

    /** Value, without content (see string::operator bool) if it is an object or an array or if already read */
    inline string value() const;

    /** Sub-elements, they can be read only once */
    inline iterator begin() const;
    inline iterator end() const;

private:
    friend class iterator;
    /* doc and position are not side by side, else ARM64 compilers read both at once, which is slow just after the write of position */
    document*   doc;
    string      n;
    const char* position; /* The parser is on this element if it is still at this position */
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

/** Document, a loop on it provides the root elements (usually a single one) */
class document {
public:
    document(const void* data, std::size_t size) { init(data, size); }
    explicit document(const std::string& s) { init(s.data(), s.size()); }
    document(const std::string&&) = delete; /* The content would not be kept */
    document(const document&) = delete;
    document& operator=(const document&) = delete;

    /** false if the content is not JSON */
    explicit operator bool() const { return !init_result; }

    /** true if the whole content was parsed, false if it is truncated, if malformed content was found in the entered elements or if the loop on the document was not done until its end */
    bool is_complete() { return !init_result && !is_malformed && !tfsjson_finish(&p); }

    iterator begin() { return init_result ? iterator() : iterator(this, p.depth); }
    iterator end() { return iterator(); }

    /** Access to the parser, for using the C functions */
    tfsjson_parser* parser() { return &p; }

private:
    friend class element;
    friend class iterator;

    void init(const void* data, std::size_t size) {
        is_malformed = false;
        init_result = tfsjson_init(&p, data, size, 0);
        if (!init_result) {
            tfsjson_finish(&p);
        }
    }

    /* Next element at a level, the deeper ones are left */
    bool next(unsigned level, string& n) {
        const int result = TFSJSON_LIKELY(p.depth == level) ? tfsjson_next(&p, &n) : next_after_leave(level, n);
        return TFSJSON_LIKELY(!result) || end_of_level(result, level, n);
    }

    /* The level is not the current one */
    int next_after_leave(unsigned level, string& n) {
        while (p.depth > level) {
            if (tfsjson_leave(&p)) {
                return TFSJSON_MORE;
            }
        }
        return p.depth < level ? TFSJSON_MORE : tfsjson_next(&p, &n);
    }

    /* No more element, always false */
    bool end_of_level(int result, unsigned level, const string& n) {
        if (result == TFSJSON_END && (n.buf ? p.depth == level : p.len != 0)) {
            is_malformed = true; /* The level is not left */
        }
        return false;
    }

    tfsjson_parser p;
    int           init_result;
    bool          is_malformed;
};

inline string element::value() const {
    string v;
    if (TFSJSON_LIKELY(doc && doc->p.buf == position) && !TFSJSON_LIKELY(!tfsjson_value(&doc->p, &v))) {
        v = string();
    }
    return v;
}

inline iterator element::begin() const {
    if (!TFSJSON_LIKELY(doc && doc->p.buf == position && !tfsjson_enter(&doc->p))) {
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
        e.position = doc->p.buf;
    }
    else {
        e.doc = nullptr;
    }
    return *this;
}

} /* namespace */

#undef TFSJSON_LIKELY

#endif /* C++11 */

#endif /* __cplusplus */

#endif

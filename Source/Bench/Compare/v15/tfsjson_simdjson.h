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
 * Replacement of the On-Demand API of simdjson 5.6.0 (classes and methods with
 * the same names in the simdjson namespace): same values, same conversions,
 * same checks of what is read. Written with tfsjson, so there is no first pass
 * on the whole content, no index in memory and no need of padding after the
 * content.
 *
 * Not provided: DOM API, builder, static reflection, see
 * Source/Doc/Simdjson.md for the differences.
 *
 * Define TFSJSON_SIMDJSON_NAMESPACE for using another namespace than simdjson
 * (e.g. for using it with the original simdjson in the same program).
 */

#ifndef TFSJSON_SIMDJSON_H
#define TFSJSON_SIMDJSON_H

#include "tfsjson.h"
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <ostream>
#include <string>
#include <type_traits>
#include <utility>
#if defined(_MSVC_LANG) && _MSVC_LANG > __cplusplus
    #define TFSJSON_SIMDJSON_CPLUSPLUS _MSVC_LANG
#else
    #define TFSJSON_SIMDJSON_CPLUSPLUS __cplusplus
#endif
#if TFSJSON_SIMDJSON_CPLUSPLUS >= 201703L || defined(_LIBCPP_VERSION) /* libc++ has it with all versions of C++ */
    #include <string_view>
    #define TFSJSON_SIMDJSON_STRING_VIEW 1
#endif
#if TFSJSON_SIMDJSON_CPLUSPLUS >= 202002L
    #include <array>
    #include <concepts>
    #include <new>
    #include <optional>
    #include <ranges>
    #include <version>
#endif
#if defined(__STDCPP_FLOAT32_T__) || defined(__STDCPP_FLOAT64_T__)
    #include <stdfloat>
#endif

#ifndef TFSJSON_SIMDJSON_NAMESPACE
    #define TFSJSON_SIMDJSON_NAMESPACE simdjson
    #define TFSJSON_SIMDJSON_DEFAULT_NAMESPACE 1
#endif

/* This is not the original simdjson */
#define TFSJSON_SIMDJSON 1

/* Options of simdjson for accepting other contents than JSON */
#if (defined(SIMDJSON_ENABLE_NAN_INF) && SIMDJSON_ENABLE_NAN_INF) || (defined(SIMDJSON_ALLOW_TRAILING_COMMAS) && SIMDJSON_ALLOW_TRAILING_COMMAS)
    #error "SIMDJSON_ENABLE_NAN_INF and SIMDJSON_ALLOW_TRAILING_COMMAS are not supported"
#endif

/** -------------------------------------------------------------------------
        Same macros as simdjson (they are the ones of simdjson if it is already included)
------------------------------------------------------------------------- **/

#ifndef SIMDJSON_TRY

/* Version of simdjson which is emulated */
#define SIMDJSON_VERSION "5.6.0"

#define SIMDJSON_CPLUSPLUS TFSJSON_SIMDJSON_CPLUSPLUS
#define SIMDJSON_CPLUSPLUS11 1
#define SIMDJSON_CPLUSPLUS14 (SIMDJSON_CPLUSPLUS >= 201402L)
#define SIMDJSON_CPLUSPLUS17 (SIMDJSON_CPLUSPLUS >= 201703L)
#define SIMDJSON_CPLUSPLUS20 (SIMDJSON_CPLUSPLUS >= 202002L)
#define SIMDJSON_CPLUSPLUS23 (SIMDJSON_CPLUSPLUS >= 202302L)
#define SIMDJSON_CPLUSPLUS26 (SIMDJSON_CPLUSPLUS >= 202602L)

#ifndef SIMDJSON_EXCEPTIONS
    #if defined(__cpp_exceptions) || defined(_CPPUNWIND) || defined(__EXCEPTIONS)
        #define SIMDJSON_EXCEPTIONS 1
    #else
        #define SIMDJSON_EXCEPTIONS 0
    #endif
#endif
#if defined(__cpp_concepts) && defined(__cpp_lib_concepts) && SIMDJSON_CPLUSPLUS20
    #define SIMDJSON_SUPPORTS_CONCEPTS 1
#else
    #define SIMDJSON_SUPPORTS_CONCEPTS 0
#endif
#define SIMDJSON_SUPPORTS_DESERIALIZATION SIMDJSON_SUPPORTS_CONCEPTS
#if defined(__cpp_lib_ranges) && SIMDJSON_SUPPORTS_CONCEPTS
    #define SIMDJSON_SUPPORTS_RANGES 1
#else
    #define SIMDJSON_SUPPORTS_RANGES 0
#endif
#if defined(__cpp_char8_t) && defined(__cpp_lib_char8_t)
    #define SIMDJSON_SUPPORTS_CHAR8_T 1
#else
    #define SIMDJSON_SUPPORTS_CHAR8_T 0
#endif

#if defined(_MSC_VER) && !defined(__clang__)
    #define simdjson_really_inline __forceinline
    #define simdjson_never_inline __declspec(noinline)
    #define simdjson_unused
    #define simdjson_warn_unused
    #define simdjson_likely(x) (x)
    #define simdjson_unlikely(x) (x)
    #define simdjson_strcasecmp _stricmp
#else
    #define simdjson_really_inline inline __attribute__((always_inline))
    #define simdjson_never_inline inline __attribute__((noinline))
    #define simdjson_unused __attribute__((unused))
    #define simdjson_warn_unused __attribute__((warn_unused_result))
    #define simdjson_likely(x) __builtin_expect(!!(x), 1)
    #define simdjson_unlikely(x) __builtin_expect(!!(x), 0)
    #define simdjson_strcasecmp strcasecmp
#endif
#define simdjson_inline simdjson_really_inline
#define SIMDJSON_STRINGIFY_(x) #x
#define SIMDJSON_STRINGIFY(x) SIMDJSON_STRINGIFY_(x)

/** Return from the current function if there is an error */
#define SIMDJSON_TRY(EXPR) { auto tfsjson_simdjson_error = (EXPR); if (tfsjson_simdjson_error) { return tfsjson_simdjson_error; } }
#endif

/* Not the ones of simdjson, which are only the expression without parentheses with MSVC */
#ifdef __GNUC__
    #define TFSJSON_SIMDJSON_LIKELY(x) __builtin_expect(!!(x), 1)
    #define TFSJSON_SIMDJSON_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
    #define TFSJSON_SIMDJSON_LIKELY(x) (x)
    #define TFSJSON_SIMDJSON_UNLIKELY(x) (x)
#endif

/* A few instructions for the short strings, same conditions as in tfsjson.c. TFSJSON_NO_WORD: none */
#if defined(TFSJSON_NO_WORD)
#elif ((defined(__SSE2__) && defined(__x86_64__)) || (defined(_M_X64) && !defined(_M_ARM64EC))) && !defined(TFSJSON_NO_SSE2)
    #ifdef __AVX2__
        #include <immintrin.h>
    #else
        #include <emmintrin.h>
    #endif
    #define TFSJSON_SIMDJSON_SSE2 1
#elif ((defined(__aarch64__) && defined(__ARM_NEON)) || (defined(_MSC_VER) && defined(_M_ARM64))) && !defined(TFSJSON_NO_NEON)
    #include <arm_neon.h>
    #define TFSJSON_SIMDJSON_NEON 1
#elif defined(__wasm_simd128__)
    #include <wasm_simd128.h>
    #define TFSJSON_SIMDJSON_SIMD128 1
#endif

/** -------------------------------------------------------------------------
        std::string_view before C++17 (simdjson also adds it to std)
------------------------------------------------------------------------- **/

#ifndef TFSJSON_SIMDJSON_STRING_VIEW
namespace TFSJSON_SIMDJSON_NAMESPACE {
namespace internal {
class string_view {
public:
    typedef char value_type;
    typedef const char* const_iterator;
    typedef const_iterator iterator;
    typedef size_t size_type;
    static constexpr size_t npos = size_t(-1);

    constexpr string_view() noexcept : count(0), first(nullptr) {}
    constexpr string_view(const char* data, size_t size) noexcept : count(size), first(data) {}
#ifdef __GNUC__
    constexpr string_view(const char* data) noexcept : count(__builtin_strlen(data)), first(data) {}
#else
    string_view(const char* data) noexcept : count(std::strlen(data)), first(data) {}
#endif
    string_view(const std::string& s) noexcept : count(s.size()), first(s.data()) {}

    constexpr const char* data() const noexcept { return first; }
    constexpr size_t size() const noexcept { return count; }
    constexpr size_t length() const noexcept { return count; }
    constexpr bool empty() const noexcept { return !count; }
    constexpr const char* begin() const noexcept { return first; }
    constexpr const char* end() const noexcept { return first + count; }
    constexpr char operator[](size_t i) const noexcept { return first[i]; }
    constexpr char front() const noexcept { return *first; }
    constexpr char back() const noexcept { return first[count - 1]; }
    void remove_prefix(size_t size) noexcept { first += size; count -= size; }
    void remove_suffix(size_t size) noexcept { count -= size; }
    string_view substr(size_t position, size_t size = npos) const noexcept {
        position = position < count ? position : count;
        return string_view(first + position, size < count - position ? size : count - position);
    }
    int compare(string_view other) const noexcept {
        const int result = count && other.count ? std::memcmp(first, other.first, count < other.count ? count : other.count) : 0;
        return result ? result : count < other.count ? -1 : count > other.count;
    }
    size_t find(char c, size_t position = 0) const noexcept {
        for (; position < count; position++) {
            if (first[position] == c) {
                return position;
            }
        }
        return npos;
    }
    size_t find(string_view other, size_t position = 0) const noexcept {
        for (; position <= count && other.count <= count - position; position++) {
            if (!other.count || !std::memcmp(first + position, other.first, other.count)) {
                return position;
            }
        }
        return npos;
    }
    size_t find_first_of(string_view characters, size_t position = 0) const noexcept { return search(characters, position, true); }
    size_t find_first_not_of(string_view characters, size_t position = 0) const noexcept { return search(characters, position, false); }
    explicit operator std::string() const { return std::string(first, count); }

    friend bool operator==(string_view a, string_view b) noexcept { return a.size() == b.size() && !a.compare(b); }
    friend bool operator!=(string_view a, string_view b) noexcept { return !(a == b); }
    friend bool operator<(string_view a, string_view b) noexcept { return a.compare(b) < 0; }
    friend bool operator>(string_view a, string_view b) noexcept { return a.compare(b) > 0; }
    friend bool operator<=(string_view a, string_view b) noexcept { return a.compare(b) <= 0; }
    friend bool operator>=(string_view a, string_view b) noexcept { return a.compare(b) >= 0; }
    friend std::ostream& operator<<(std::ostream& out, string_view s) { return out.write(s.data(), (std::streamsize)s.size()); }

private:
    size_t search(string_view characters, size_t position, bool is_in) const noexcept {
        while (position < count && (characters.find(first[position]) != npos) != is_in) {
            position++;
        }
        return position < count ? position : npos;
    }
    /* Same order as in the standard library of GCC: the linker may keep the version of a function which is not inlined from a file built with C++17 */
    size_t      count;
    const char* first;
};
}
}
namespace std {
using string_view = TFSJSON_SIMDJSON_NAMESPACE::internal::string_view;
template<> struct hash<TFSJSON_SIMDJSON_NAMESPACE::internal::string_view> {
    size_t operator()(TFSJSON_SIMDJSON_NAMESPACE::internal::string_view s) const noexcept {
        size_t result = 5381;
        for (size_t i = 0; i < s.size(); i++) {
            result = result * 33 + (unsigned char)s[i];
        }
        return result;
    }
};
}
#endif

namespace TFSJSON_SIMDJSON_NAMESPACE {

enum {
    SIMDJSON_VERSION_MAJOR = 5,
    SIMDJSON_VERSION_MINOR = 6,
    SIMDJSON_VERSION_REVISION = 0
};

/** Biggest content */
constexpr size_t SIMDJSON_MAXSIZE_BYTES = 0xFFFFFFFF;
/** Bytes after the content which simdjson needs, they are not needed here */
constexpr size_t SIMDJSON_PADDING = 64;
/** Nesting levels, the limit of tfsjson is 1023 */
constexpr size_t DEFAULT_MAX_DEPTH = 1024;
constexpr size_t SIMDJSON_MAX_DEPTH = SIMDJSON_MAXSIZE_BYTES / 2;

/** -------------------------------------------------------------------------
        Errors
------------------------------------------------------------------------- **/

enum error_code {
    SUCCESS = 0,
    CAPACITY,
    MEMALLOC,
    TAPE_ERROR,
    DEPTH_ERROR,
    STRING_ERROR,
    T_ATOM_ERROR,
    F_ATOM_ERROR,
    N_ATOM_ERROR,
    NUMBER_ERROR,
    BIGINT_ERROR,
    UTF8_ERROR,
    UNINITIALIZED,
    EMPTY,
    UNESCAPED_CHARS,
    UNCLOSED_STRING,
    UNSUPPORTED_ARCHITECTURE,
    INCORRECT_TYPE,
    NUMBER_OUT_OF_RANGE,
    INDEX_OUT_OF_BOUNDS,
    NO_SUCH_FIELD,
    IO_ERROR,
    INVALID_JSON_POINTER,
    INVALID_URI_FRAGMENT,
    UNEXPECTED_ERROR,
    PARSER_IN_USE,
    OUT_OF_ORDER_ITERATION,
    INSUFFICIENT_PADDING,
    INCOMPLETE_ARRAY_OR_OBJECT,
    SCALAR_DOCUMENT_AS_VALUE,
    OUT_OF_BOUNDS,
    TRAILING_CONTENT,
    OUT_OF_CAPACITY,
    UNKNOWN_FIELD,
    UNCLOSED_COMMENT,
    NUM_ERROR_CODES
};

/** Text of an error */
const char* error_message(error_code error) noexcept;
/** The content can not be read after this error */
inline bool is_fatal(error_code error) noexcept { return error == TAPE_ERROR || error == INCOMPLETE_ARRAY_OR_OBJECT; }
inline std::ostream& operator<<(std::ostream& out, error_code error) { return out << error_message(error); }

namespace internal {
/* std::string_view is not the same class with all versions of C++. The functions in the .cpp file use this one instead, so the library is built
 * once and can be used with any version */
struct text_view {
    const char* data;
    size_t      size;
    text_view() noexcept : data(nullptr), size(0) {}
    text_view(const char* data_, size_t size_) noexcept : data(data_), size(size_) {}
    text_view(std::string_view s) noexcept : data(s.data()), size(s.size()) {}
    operator std::string_view() const noexcept { return std::string_view(data, size); }
};
}

/** Thrown by the conversions of a result if there is an error */
struct simdjson_error : public std::exception {
    simdjson_error(error_code error) noexcept : code(error) {}
    const char* what() const noexcept override { return error_message(code); }
    error_code error() const noexcept { return code; }

private:
    error_code code;
};

template<typename T> struct simdjson_result;

namespace internal {
/* Types which can not be created, for a result which has no conversion */
struct no_rvalue_conversion { no_rvalue_conversion() = delete; };
struct no_lvalue_conversion { no_lvalue_conversion() = delete; };

/* A value or an error */
template<typename T> class result_base {
public:
    typedef T value_type;
    typedef error_code error_type;

    simdjson_inline result_base() noexcept : first(), second(UNINITIALIZED) {}
    simdjson_inline result_base(error_code error) noexcept : first(), second(error) {}
    simdjson_inline result_base(T&& value) noexcept : first(std::move(value)), second(SUCCESS) {}
    simdjson_inline result_base(T&& value, error_code error) noexcept : first(std::move(value)), second(error) {}

    /** Error, SUCCESS if there is a value */
    simdjson_inline error_code error() const noexcept { return second; }
    simdjson_inline bool has_value() const noexcept { return !second; }
    /** Get the value if there is no error */
    simdjson_warn_unused simdjson_inline error_code get(T& value) && noexcept {
        if (TFSJSON_SIMDJSON_LIKELY(!second)) {
            value = std::move(first);
        }
        return second;
    }
    simdjson_inline void tie(T& value, error_code& error) && noexcept {
        error = second;
        if (!error) {
            value = std::move(first);
        }
    }
    /** Value, without check of the error */
    simdjson_inline const T& value_unsafe() const& noexcept { return first; }
    simdjson_inline T& value_unsafe() & noexcept { return first; }
    simdjson_inline T&& value_unsafe() && noexcept { return std::move(first); }

#if SIMDJSON_EXCEPTIONS
    /* Value, a simdjson_error is thrown if there is an error */
    typedef typename std::conditional<std::is_copy_constructible<T>::value && std::is_trivially_copyable<T>::value, no_rvalue_conversion, T>::type rvalue_conversion_type;
    typedef typename std::conditional<std::is_copy_constructible<T>::value, T, no_lvalue_conversion>::type lvalue_conversion_type;
    simdjson_inline T& value() & noexcept(false) { check(); return first; }
    simdjson_inline T&& value() && noexcept(false) { check(); return std::move(first); }
    simdjson_inline T&& take_value() && noexcept(false) { check(); return std::move(first); }
    simdjson_inline T& operator*() & noexcept(false) { check(); return first; }
    simdjson_inline T&& operator*() && noexcept(false) { check(); return std::move(first); }
    simdjson_inline T* operator->() noexcept(false) { check(); return &first; }
    simdjson_inline const T* operator->() const noexcept(false) { check(); return &first; }
    simdjson_inline operator rvalue_conversion_type() && noexcept(false) { check(); return std::move(first); }
    simdjson_inline operator lvalue_conversion_type() const& noexcept(false) { check(); return first; }
#endif

protected:
#if SIMDJSON_EXCEPTIONS
    simdjson_inline void check() const noexcept(false) {
        if (TFSJSON_SIMDJSON_UNLIKELY(second)) {
            throw simdjson_error(second);
        }
    }
#endif
    T          first;
    error_code second;
};

/* Class providing the functions of a result: only the ones above, except for the classes of ondemand */
template<typename T> struct functions { typedef result_base<T> type; };
}

/** Value returned by a function, or error. Functions of the value can be called directly: nothing is done if there is already an error */
template<typename T> struct simdjson_result : public internal::functions<T>::type {
    typedef typename internal::functions<T>::type base;

    simdjson_inline simdjson_result() noexcept : base() {}
    simdjson_inline simdjson_result(error_code error) noexcept : base(error) {}
    simdjson_inline simdjson_result(T&& value) noexcept : base(std::move(value)) {}
    simdjson_inline simdjson_result(T&& value, error_code error) noexcept : base(std::move(value), error) {}

    /** Same result, or this value if the error is NO_SUCH_FIELD */
    simdjson_warn_unused simdjson_inline simdjson_result default_if_missing(T value) && noexcept {
        if (this->error() == NO_SUCH_FIELD) {
            return simdjson_result(std::move(value));
        }
        return std::move(*this);
    }
};

/** Result for which more types can be requested */
template<> struct simdjson_result<std::string_view> : public internal::result_base<std::string_view> {
    using internal::result_base<std::string_view>::result_base;
    using internal::result_base<std::string_view>::get;
    simdjson_inline simdjson_result() noexcept {}
    simdjson_warn_unused error_code get(std::string& value) && {
        if (!second) {
            value.assign(first.data(), first.size());
        }
        return second;
    }
    simdjson_warn_unused simdjson_inline simdjson_result default_if_missing(std::string_view value) && noexcept { return second == NO_SUCH_FIELD ? simdjson_result(std::move(value)) : *this; }
};
namespace internal {
/* Decoded string, or if there is no pointer the size is an error */
simdjson_inline simdjson_result<std::string_view> to_result(text_view x) noexcept {
    return TFSJSON_SIMDJSON_LIKELY(x.data != nullptr) ? simdjson_result<std::string_view>(std::string_view(x.data, x.size)) : simdjson_result<std::string_view>(error_code(x.size));
}
}

#if SIMDJSON_EXCEPTIONS
template<typename T> inline std::ostream& operator<<(std::ostream& out, simdjson_result<T> value) { return out << value.value(); }
#endif

/** -------------------------------------------------------------------------
        Content
------------------------------------------------------------------------- **/

/** Content, capacity is the count of bytes which are readable (it can be the size, no padding is needed) */
class padded_string_view : public std::string_view {
public:
    padded_string_view() noexcept : total(0) {}
    explicit padded_string_view(const char* s, size_t len, size_t capacity) noexcept : std::string_view(s, len), total(capacity) {}
    explicit padded_string_view(const uint8_t* s, size_t len, size_t capacity) noexcept : std::string_view((const char*)s, len), total(capacity) {}
#if SIMDJSON_SUPPORTS_CHAR8_T
    explicit padded_string_view(const char8_t* s, size_t len, size_t capacity) noexcept : std::string_view((const char*)s, len), total(capacity) {}
#endif
    explicit padded_string_view(const std::string& s) noexcept : std::string_view(s.data(), s.size()), total(s.capacity()) {}
    explicit padded_string_view(std::string_view s, size_t capacity) noexcept : std::string_view(s), total(capacity) {}

    size_t capacity() const noexcept { return total; }
    size_t padding() const noexcept { return total - length(); }
    bool has_sufficient_padding() const noexcept { return true; }
    bool use_trailing_whitespace_as_padding() noexcept { return false; }
    bool remove_utf8_bom() noexcept {
        if (length() < 3 || std::memcmp(data(), "\xEF\xBB\xBF", 3)) {
            return false;
        }
        remove_prefix(3);
        total -= 3;
        return true;
    }

private:
    size_t total;
};

/** Content in its own memory, followed by SIMDJSON_PADDING zeros */
struct padded_string final {
    explicit padded_string() noexcept : buf(nullptr), len(0) {}
    explicit padded_string(size_t length) noexcept;
    explicit padded_string(const char* data, size_t length) noexcept;
#if SIMDJSON_SUPPORTS_CHAR8_T
    explicit padded_string(const char8_t* data, size_t length) noexcept : padded_string((const char*)data, length) {}
#endif
    padded_string(const std::string& s) noexcept : padded_string(s.data(), s.size()) {}
    padded_string(std::string_view s) noexcept : padded_string(s.data(), s.size()) {}
    padded_string(padded_string&& other) noexcept : buf(other.buf), len(other.len) { other.buf = nullptr; other.len = 0; }
    padded_string& operator=(padded_string&& other) noexcept { padded_string moved(std::move(other)); swap(moved); return *this; }
    padded_string(const padded_string&) = delete;
    padded_string& operator=(const padded_string&) = delete;
    ~padded_string() noexcept { std::free(buf); }

    void swap(padded_string& other) noexcept { std::swap(buf, other.buf); std::swap(len, other.len); }
    size_t size() const noexcept { return len; }
    size_t length() const noexcept { return len; }
    const char* data() const noexcept { return buf; }
    char* data() noexcept { return buf; }
    const uint8_t* u8data() const noexcept { return (const uint8_t*)buf; }
    bool append(const char* data, size_t length) noexcept;
    operator std::string_view() const { return std::string_view(buf, len); }
    operator padded_string_view() const noexcept { return padded_string_view(buf, len, len + SIMDJSON_PADDING); }

    /** Content of a file, IO_ERROR if it can not be read */
    static simdjson_result<padded_string> load(std::string_view path) noexcept { return load_file(std::string(path.data(), path.size()).c_str()); }
#if defined(_WIN32) && SIMDJSON_CPLUSPLUS17
    static simdjson_result<padded_string> load(std::wstring_view path) noexcept { return load_file(std::wstring(path).c_str()); }
#endif

private:
    friend class padded_string_builder;
    static simdjson_result<padded_string> load_file(const char* path) noexcept;
#ifdef _WIN32
    static simdjson_result<padded_string> load_file(const wchar_t* path) noexcept;
#endif
    static simdjson_result<padded_string> read_file(void* file) noexcept;
    char*  buf;
    size_t len;
};

inline std::ostream& operator<<(std::ostream& out, const padded_string& s) { return out.write(s.data(), (std::streamsize)s.size()); }

/** Creation of a content by parts */
class padded_string_builder {
public:
    padded_string_builder(size_t capacity = 0) noexcept;
    padded_string_builder(padded_string_builder&& other) noexcept : content(std::move(other.content)), capacity(other.capacity) { other.capacity = 0; }
    padded_string_builder& operator=(padded_string_builder&& other) noexcept { content = std::move(other.content); std::swap(capacity, other.capacity); return *this; }

    /** false if there is not enough memory */
    bool append(const char* data, size_t length) noexcept;
    bool append(std::string_view s) noexcept { return append(s.data(), s.size()); }
    size_t length() const noexcept { return content.size(); }
    /** Copy of the content */
    padded_string build() const noexcept { return padded_string(content.data(), content.size()); }
    /** Content without copy, the builder is then empty */
    padded_string convert() noexcept;

private:
    bool reserve(size_t needed) noexcept;
    padded_string content;
    size_t        capacity;
};

/* Nothing to do for these functions and classes, which add a padding after a content if it is needed by simdjson: no padding is needed here */
inline padded_string_view pad(std::string& s) noexcept { return padded_string_view(s.data(), s.size(), s.size()); }
inline padded_string_view pad_with_reserve(std::string& s) noexcept { return padded_string_view(s.data(), s.size(), s.size()); }
struct padded_input {
    explicit padded_input(std::string_view s) : content(s, s.size()) {}
    explicit padded_input(const char* data, size_t length) : content(data, length, length) {}
    explicit padded_input(const std::string& s) : content(s) {}
    padded_input(std::string&&) = delete;
    padded_input(const std::string&&) = delete;
    bool is_view() const noexcept { return true; }
    operator padded_string_view() const noexcept { return content; }

private:
    padded_string_view content;
};

/** Content of a file (here it is read, not mapped) */
#define SIMDJSON_HAS_PADDED_MEMORY_MAP 1
class padded_memory_map {
public:
    explicit padded_memory_map(const char* path) noexcept { error = padded_string::load(path).get(content); }
    bool is_valid() const noexcept { return !error; }
    padded_string_view view() const noexcept { return content; }

private:
    padded_string content;
    error_code    error;
};

/** Part of a content with several documents, so each part can be read by another thread. The end of each part is after the next delimiter */
namespace internal { text_view slice_at(text_view data, char delimiter, size_t block_size, size_t index) noexcept; }
inline padded_string_view slice_at(padded_string_view data, char delimiter, size_t block_size, size_t index) noexcept {
    const internal::text_view x = internal::slice_at(std::string_view(data), delimiter, block_size, index);
    return x.size ? padded_string_view(x.data, x.size, data.capacity() - (size_t)(x.data - data.data())) : padded_string_view();
}

/** Copy a content without the whitespaces which are outside the strings, dst has at least len bytes. The content is not checked, except that the last string
 *  has an end */
simdjson_warn_unused error_code minify(const char* buf, size_t len, char* dst, size_t& dst_len) noexcept;

/** Replace by spaces the comments (the ones of C++) and the commas between the last value and the end of its array or object. Line feeds are kept */
simdjson_warn_unused error_code strip_comments(const char* src, char* dst, size_t len) noexcept;
inline simdjson_warn_unused error_code strip_comments(char* buf, size_t len) noexcept { return strip_comments(buf, buf, len); }

/** Test if a content is valid UTF-8 */
simdjson_warn_unused bool validate_utf8(const char* buf, size_t len) noexcept;
inline bool validate_utf8(std::string_view s) noexcept { return validate_utf8(s.data(), s.size()); }
inline bool validate_utf8(const std::string& s) noexcept { return validate_utf8(s.data(), s.size()); }

namespace ondemand {
class array;
class array_iterator;
class document;
class document_reference;
class document_stream;
class field;
class object;
class object_iterator;
class parser;
class raw_json_string;
class value;
struct number;

/** Type of a value, from its first character */
enum class json_type {
    unknown = 0,
    array = 1,
    object,
    number,
    string,
    boolean,
    null
};
std::ostream& operator<<(std::ostream& out, json_type type);

/** Type of a number */
enum class number_type {
    floating_point_number = 1,  /* Decimal separator, or exponent */
    signed_integer,             /* From -2^63 to 2^63 - 1 */
    unsigned_integer,           /* From 2^63 to 2^64 - 1 */
    big_integer                 /* Others */
};
std::ostream& operator<<(std::ostream& out, number_type type);
}
using ondemand::number_type;

/** Functions called by a parser for its memory. nullptr: not enough memory */
struct buffer_allocator {
    void* (*allocate)(void* context, size_t size) noexcept;
    void  (*deallocate)(void* context, void* pointer, size_t size) noexcept;
    void* context;
};

/** -------------------------------------------------------------------------
        Internal: current place in the content
------------------------------------------------------------------------- **/

namespace internal {

/* Characters: the lowest 3 bits are the type of the value they start (ondemand::json_type) */
enum {
    is_type = 7,
    is_end  = 8,        /* Whitespace, bracket, comma or colon: may follow a number or a literal */
    escape_offset = 4   /* After a backslash: place in the list of the characters having an escape sequence, 0 if it is not a simple one */
};
extern const unsigned char characters[256];

struct state;

/* Place of a value. It is small enough for being always in 2 registers, so it is provided by value to the functions which are not inline
 * len: remaining length of the content at the start of the value, this is its position
 * level: tfsjson_parser::depth when the value is announced, or for an array or object the one of its elements
 * Both are in a single integer, else the compilers waste time with building a register having both */
struct place {
    state*   it;
    uint64_t len_level;

    simdjson_inline place() noexcept : it(nullptr), len_level(0) {}
    simdjson_inline place(state* it_, uint64_t len_level_) noexcept : it(it_), len_level(len_level_) {}
    simdjson_inline place(state* it_, unsigned len, unsigned level) noexcept : it(it_), len_level(len | (uint64_t)level << 32) {}
    simdjson_inline unsigned len() const noexcept { return (unsigned)len_level; }
    simdjson_inline unsigned level() const noexcept { return (unsigned)(len_level >> 32); }
    simdjson_inline void enter() noexcept { len_level += (uint64_t)2 << 32; }
    simdjson_inline void leave() noexcept { len_level -= (uint64_t)2 << 32; }
    simdjson_inline const char* start() const noexcept;
};

/* Copy of a string just provided by tfsjson. With ARM64, compilers read its start and its length with a single instruction, then what needs only the start
 * (e.g. copy of the first characters) waits for the computing of the length: the start is read alone */
static simdjson_inline tfsjson_string copy_of(const tfsjson_string& s) noexcept {
    tfsjson_string result;
#if defined(__aarch64__) || defined(_M_ARM64)
    result.buf = *(const char* const volatile*)&s.buf;
#else
    result.buf = s.buf;
#endif
    result.len = s.len;
    result.flags = s.flags;
    return result;
}

/* Constructors from a place: not from a class based on it, e.g. an array must be created from a value with the conversion of value */
template<typename T> using only_place = typename std::enable_if<std::is_same<T, place>::value, int>::type;

/* Called with each value found with wildcards */
struct found_value {
    void (*call)(void* callback, place v);
    void* callback;
};
template<typename Func, typename Value> struct found_value_caller { static void call(void* callback, place v) { (*static_cast<Func*>(callback))(Value(v)); } };
template<typename Func> simdjson_inline found_value get_found_value(Func& callback) noexcept {
    const found_value x = { found_value_caller<Func, ondemand::value>::call, const_cast<void*>(static_cast<const void*>(std::addressof(callback))) };
    return x;
}

/* This is in the memory of the parser, other classes have only a pointer to it. What is not inline is only for the unusual cases.
 * After a function looking for a value, this value is the current place */
struct state {
    enum { finished = -1 };         /* Instead of an error code: no more elements */
    enum { root_level = 1 };        /* tfsjson_parser::depth of the root value */

    tfsjson_parser p;
    tfsjson_string n;               /* Name of the current element */
    const char*    end;             /* End of the content, without the whitespaces at the end */
    uintptr_t      copy;            /* From the address of the content to the one of its copy */
    uintptr_t      last_32;         /* Last address of a string for which 32 bytes can be read and copied, 0 if there is no memory for the copy */
    uintptr_t      last_end;        /* Last address of the end of a string which can be read by blocks */
    const char*    begin;
    const char*    limit;           /* End of the content */
    size_t         capacity;        /* Count of readable bytes, from begin */
    error_code     error;           /* The content can not be read after the current place */
    unsigned       root;            /* Position of the root value */
    unsigned       read_again;      /* Position of the last value read again after it was read, 0 if the current place changed */
    char*          memory;          /* 2 copies of the strings, at the same position as in the content: short ones, and the others which may be decoded */
    size_t         memory_size;
    size_t         decoded_end;     /* End of the last string of the second copy, at least 3 */
    size_t         max_depth;       /* Only for validate() and visit() */
    const buffer_allocator* allocator;          /* For the next memory, nullptr for the C library */
    const buffer_allocator* memory_allocator;   /* Used for the current memory */
    unsigned       starts[1025];    /* Position of the array or object which was the last one entered at each level, 1 if not known, 0 if none */

    state() noexcept : p(), n(), end(nullptr), last_32(0), last_end(0), begin(nullptr), limit(nullptr), error(UNINITIALIZED), read_again(0), memory(nullptr), memory_size(0), allocator(nullptr), memory_allocator(nullptr), starts() {}
    ~state() { release(); }
    void release() noexcept;
    state(const state&) = delete;
    state& operator=(const state&) = delete;

    error_code start(const char* buf, size_t len, size_t capacity) noexcept;
    void rewind() noexcept;
    simdjson_inline unsigned position() const noexcept { return (unsigned)p.len; } /* The content is less than 4 GiB */
    simdjson_inline place current() noexcept { return place(this, position(), p.depth); }
    simdjson_inline place root_place() noexcept { return place(this, root, root_level); }
    simdjson_result<const char*> location() noexcept;
    bool is_finished() noexcept;
    int32_t depth() noexcept;
    void leave_empty() noexcept;

    /* Go to the next element, bracket is the end of the array or object */
    simdjson_inline int next(unsigned level, char bracket) noexcept {
        const int result = TFSJSON_SIMDJSON_LIKELY(p.depth == level) ? tfsjson_next(&p, &n) : next_after_leave(level);
        if (TFSJSON_SIMDJSON_LIKELY(!result && !n.buf == (bracket == ']'))) {
            return SUCCESS;
        }
        if (TFSJSON_SIMDJSON_LIKELY(result == TFSJSON_END && p.depth < level && n.buf && *n.buf == bracket && !n.flags && !error)) {
            return finished;
        }
        return end_of_level(result, level, bracket);
    }
    int next_after_leave(unsigned level) noexcept;
    int end_of_level(int result, unsigned level, char bracket) noexcept;
    int next_not_valid(char bracket) noexcept;
    error_code leave(unsigned level) noexcept;
    error_code unclosed() noexcept;

    /* Enter in an array or object, or continue if it is already entered */
    simdjson_inline error_code enter(place& v, char bracket) noexcept {
        if (!TFSJSON_SIMDJSON_LIKELY(*v.start() == bracket)) {
            return INCORRECT_TYPE;
        }
        if (TFSJSON_SIMDJSON_LIKELY(position() == v.len() && !tfsjson_enter(&p))) {
            v.enter();
            starts[v.level() >> 1] = v.len();
            return SUCCESS;
        }
        v.enter();
        return enter_slow(v);
    }
    error_code enter_slow(place v) noexcept;
    /* Go back before the first element, if it is not already there */
    simdjson_inline error_code go_to_first(place v) noexcept { return TFSJSON_SIMDJSON_LIKELY(is_at_first(v)) ? SUCCESS : restart(v); }
    simdjson_inline bool is_at_first(place v) const noexcept { return position() == v.len() - 1 && !p.flags; }
    error_code restart(place v) noexcept;
    /* Move to a value, flags are the ones of tfsjson_parser */
    void move(unsigned len, unsigned level, unsigned flags) noexcept;

    /* String, number or literal. The current place is not changed if there is an error, or if the value is not at the current place
     * The type is tested with the first character, as type() does it, so it is done only once if the caller already requested the type */
    simdjson_inline error_code scalar(place v, ondemand::json_type type, tfsjson_string& s) noexcept {
        if (TFSJSON_SIMDJSON_LIKELY(type_of(v) == type) && TFSJSON_SIMDJSON_LIKELY(position() == v.len() && !tfsjson_value(&p, &s))) {
            return SUCCESS;
        }
        return scalar_slow(v, type, s);
    }
    error_code scalar_slow(place v, ondemand::json_type type, tfsjson_string& s) noexcept;
    static simdjson_inline ondemand::json_type type_of(place v) noexcept { return ondemand::json_type(characters[(unsigned char)*v.start()] & is_type); }
    error_code failed(place v, error_code e) noexcept;

    /* What follows a number or a literal is valid */
    simdjson_inline bool is_ended(const tfsjson_string& s) const noexcept {
        const char* const after = s.buf + (size_t)s.len;
        return TFSJSON_SIMDJSON_LIKELY(after < end) ? (characters[(unsigned char)*after] & is_end) != 0 : after == end;
    }

    /* Most usual numbers: only digits and at most one decimal separator which is not the last character (flags), no useless 0 at the start,
     * and at least 2 characters after for reading the first 2 digits and what follows the number */
    static simdjson_inline bool is_usual(place v, const tfsjson_string& s, bool is_negative) noexcept {
        if (!TFSJSON_SIMDJSON_LIKELY(s.flags & ~0x2FU && (unsigned)s.len + 1 < v.len())) {
            return false;
        }
        /* First digit then next character: from 0x000A to 0x09FF if it is valid */
        const unsigned first = ((unsigned)(unsigned char)s.buf[is_negative] << 8 | (unsigned char)s.buf[is_negative + 1]) ^ 0x3030;
        return first - 0x000A < 0x0A00 - 0x000A && characters[(unsigned char)s.buf[(size_t)s.len]] & is_end;
    }
    simdjson_inline simdjson_result<double> to_double(place v, const tfsjson_string& s) noexcept {
        double x;
        if (TFSJSON_SIMDJSON_LIKELY(is_usual(v, s, *s.buf == '-') && !tfsjson_to_double(&s, &x))) {
            return simdjson_result<double>(std::move(x));
        }
        return to_double_slow(v, s);
    }
    static simdjson_inline bool is_usual_integer(place v, const tfsjson_string& s, bool is_negative) noexcept {
        return s.flags >> 4 == 1 && s.len <= 18 && is_usual(v, s, is_negative); /* 18 digits always fit */
    }
    simdjson_inline simdjson_result<uint64_t> to_uint64(place v, const tfsjson_string& s) noexcept {
        if (!TFSJSON_SIMDJSON_LIKELY(is_usual_integer(v, s, false))) {
            return to_uint64_slow(v, s);
        }
        return to_integer(s.buf, (unsigned)s.len);
    }
    simdjson_inline simdjson_result<int64_t> to_int64(place v, const tfsjson_string& s) noexcept {
        const bool is_negative = *s.buf == '-';
        if (!TFSJSON_SIMDJSON_LIKELY(is_usual_integer(v, s, is_negative))) {
            return to_int64_slow(v, s);
        }
        const int64_t x = (int64_t)to_integer(s.buf + is_negative, (unsigned)s.len - is_negative);
        return is_negative ? -x : x + 0;
    }
    static simdjson_inline uint64_t to_integer(const char* p, unsigned len) noexcept {
        uint64_t result = 0;
        for (const char* const last = p + len; p < last; p++) {
            result = result * 10 + (unsigned char)(*p - '0');
        }
        return result;
    }
    simdjson_result<double> to_double_slow(place v, const tfsjson_string& s) noexcept;
    simdjson_result<uint64_t> to_uint64_slow(place v, const tfsjson_string& s) noexcept;
    simdjson_result<int64_t> to_int64_slow(place v, const tfsjson_string& s) noexcept;
    simdjson_result<float> to_float(place v, const tfsjson_string& s) noexcept;

    /* Decoded string, in the memory of the parser. Most of strings are short, without escape sequence and ASCII */
    simdjson_inline simdjson_result<std::string_view> text(const tfsjson_string& s, int mode) noexcept {
#if defined(TFSJSON_SIMDJSON_SSE2) || defined(TFSJSON_SIMDJSON_NEON) || defined(TFSJSON_SIMDJSON_SIMD128)
        if (TFSJSON_SIMDJSON_LIKELY(s.len <= 32 && !(s.flags & TFSJSON_ENCODED) && (uintptr_t)s.buf <= last_32)) {
            char* const out = (char*)((uintptr_t)s.buf + copy);
            if (TFSJSON_SIMDJSON_LIKELY(copy_32(out, s.buf, (unsigned)s.len))) {
                return std::string_view(out, (size_t)s.len);
            }
        }
#endif
        return to_result(text_slow(s.buf, (unsigned)s.len, mode));
    }
    /* mode: 0, or what is done with the lone surrogates */
    enum { replacement = 1, wobbly = 2 };   /* Replaced by U+FFFD, or encoded as the other characters */
    text_view text_slow(const char* buf, unsigned len, int mode) noexcept;
    text_view text_first(const char* buf, unsigned len, int mode) noexcept;

    /* Copy 32 bytes, return true if the first len ones (at least 1) are ASCII and are not control characters: a signed comparison finds both */
#if defined(TFSJSON_SIMDJSON_SSE2) && defined(__AVX2__)
    static simdjson_inline bool copy_32(char* out, const char* in, unsigned len) noexcept {
        const __m256i x = _mm256_loadu_si256((const __m256i*)(const void*)in);
        _mm256_storeu_si256((__m256i*)(void*)out, x);
        return is_only_after(len, (unsigned)_mm256_movemask_epi8(_mm256_cmpgt_epi8(_mm256_set1_epi8(0x20), x)));
    }
#elif defined(TFSJSON_SIMDJSON_SSE2)
    static simdjson_inline bool copy_32(char* out, const char* in, unsigned len) noexcept {
        const __m128i first = _mm_set1_epi8(0x20), x = _mm_loadu_si128((const __m128i*)(const void*)in), y = _mm_loadu_si128((const __m128i*)(const void*)(in + 16));
        _mm_storeu_si128((__m128i*)(void*)out, x);
        _mm_storeu_si128((__m128i*)(void*)(out + 16), y);
        return is_only_after(len, (unsigned)_mm_movemask_epi8(_mm_cmpgt_epi8(first, x)) | (unsigned)_mm_movemask_epi8(_mm_cmpgt_epi8(first, y)) << 16);
    }
#elif defined(TFSJSON_SIMDJSON_NEON)
    static simdjson_inline bool copy_32(char* out, const char* in, unsigned len) noexcept {
        const int8x16_t first = vdupq_n_s8(0x20), x = vld1q_s8((const int8_t*)in), y = vld1q_s8((const int8_t*)in + 16);
        vst1q_s8((int8_t*)out, x);
        vst1q_s8((int8_t*)out + 16, y);
        const uint8x16_t bits = vreinterpretq_u8_u64(vdupq_n_u64(0x8040201008040201ULL));
        uint8x16_t found = vpaddq_u8(vandq_u8(vcltq_s8(x, first), bits), vandq_u8(vcltq_s8(y, first), bits));
        found = vpaddq_u8(found, found);
        found = vpaddq_u8(found, found);
        return is_only_after(len, vgetq_lane_u32(vreinterpretq_u32_u8(found), 0));
    }
#elif defined(TFSJSON_SIMDJSON_SIMD128)
    static simdjson_inline bool copy_32(char* out, const char* in, unsigned len) noexcept {
        const v128_t first = wasm_i8x16_splat(0x20), x = wasm_v128_load(in), y = wasm_v128_load(in + 16);
        wasm_v128_store(out, x);
        wasm_v128_store(out + 16, y);
        return is_only_after(len, (unsigned)wasm_i8x16_bitmask(wasm_i8x16_lt(x, first)) | (unsigned)wasm_i8x16_bitmask(wasm_i8x16_lt(y, first)) << 16);
    }
#endif
    /* A bit per byte. If len is 0 the other bytes are also tested, this is not a problem */
    static simdjson_inline bool is_only_after(unsigned len, unsigned found) noexcept { return !((uint64_t)found << (-(int)len & 63)); }

    /* Less usual requests */
    simdjson_result<double> double_in_string(place v, tfsjson_string& s) noexcept;
    simdjson_result<float> float_in_string(place v, tfsjson_string& s) noexcept;
    simdjson_result<uint64_t> uint64_in_string(place v, tfsjson_string& s) noexcept;
    simdjson_result<int64_t> int64_in_string(place v, tfsjson_string& s) noexcept;
    error_code get_number(place v, tfsjson_string& s, ondemand::number& result) noexcept;
    simdjson_result<number_type> type_of_number(place v, bool is_document) noexcept;
    simdjson_result<bool> is_integer(place v, bool is_document) noexcept;
    text_view raw_token(place v) noexcept;
    error_code raw_json(place v, text_view& result) noexcept;
    error_code find(place object, text_view key) noexcept;
    error_code find_unordered(place object, text_view key) noexcept;
    error_code at(place array, size_t index) noexcept;
    error_code at_pointer(place v, text_view pointer) noexcept;
    error_code at_path(place v, text_view path) noexcept;
    error_code for_each(place v, text_view path, found_value callback) noexcept;
    simdjson_result<size_t> count(place v, char bracket) noexcept;
    simdjson_result<bool> is_empty(place v, char bracket) noexcept;
    error_code validate() noexcept;

private:
    friend class walk;
    /* The array or object at this place is entered (and maybe left), the current place is in it */
    bool is_entered(place v) const noexcept { return starts[v.level() >> 1] == v.len() && position() < v.len(); }
    bool is_in(place v) const noexcept { return p.depth >= v.level() && starts[v.level() >> 1] == v.len(); }
    error_code set_error(error_code e) noexcept;
    error_code start_at_root(place v) noexcept;
};

simdjson_inline const char* place::start() const noexcept { return it->end - len(); }

text_view unescape(const tfsjson_string& s, uint8_t*& dst, int mode) noexcept;

/* JSON text without the whitespaces after a number, string or literal */
text_view trimmed(text_view x) noexcept;
inline simdjson_result<std::string_view> trimmed(simdjson_result<std::string_view>&& x) noexcept {
    std::string_view s;
    SIMDJSON_TRY(std::move(x).get(s));
    return std::string_view(trimmed(text_view(s)));
}

/* How to get the place of a value from the classes containing it */
template<typename T> struct access;
template<typename T> struct access<simdjson_result<T>> {
    enum { is_document = access<T>::is_document };
    static simdjson_inline bool is_end(const place& v, const char* p) noexcept { return access<T>::is_end(v, p); }
    static simdjson_inline error_code open(simdjson_result<T>& x, place& v, char bracket) noexcept { return TFSJSON_SIMDJSON_LIKELY(!x.error()) ? access<T>::open(x.value_unsafe(), v, bracket) : x.error(); }
    static simdjson_inline error_code get(const simdjson_result<T>& x, state*& it) noexcept { return TFSJSON_SIMDJSON_LIKELY(!x.error()) ? access<T>::get(x.value_unsafe(), it) : x.error(); }
};

/* Copy of a string in the class chosen by the caller, the last parameter is 0 */
template<typename String, typename View> simdjson_inline auto assign(String& receiver, View x, int) -> decltype(receiver.assign(x.data(), x.size()), void()) { receiver.assign(x.data(), x.size()); }
template<typename String, typename View> simdjson_inline auto assign(String& receiver, View x, long) -> decltype(receiver = String(x), void()) { receiver = String(x); }
#if SIMDJSON_SUPPORTS_CHAR8_T
template<typename String> simdjson_inline void assign(String& receiver, std::string_view x, ...) { assign(receiver, std::u8string_view((const char8_t*)x.data(), x.size()), 0); }
#endif
}

#if SIMDJSON_SUPPORTS_CONCEPTS
/** -------------------------------------------------------------------------
        C++20: types of the user and of the standard library in get()
------------------------------------------------------------------------- **/

struct deserialize_tag;

template<typename Tag, typename... Args> concept tag_invocable = requires(Tag tag, Args... args) { tag_invoke(std::forward<Tag>(tag), std::forward<Args>(args)...); };
template<typename Tag, typename... Args> concept nothrow_tag_invocable = tag_invocable<Tag, Args...> && requires(Tag tag, Args... args) {
    { tag_invoke(std::forward<Tag>(tag), std::forward<Args>(args)...) } noexcept;
};

/** Types with their own function in the API */
template<typename T> struct is_builtin_deserializable : std::false_type {};
template<> struct is_builtin_deserializable<int64_t> : std::true_type {};
template<> struct is_builtin_deserializable<uint64_t> : std::true_type {};
template<> struct is_builtin_deserializable<double> : std::true_type {};
template<> struct is_builtin_deserializable<bool> : std::true_type {};
template<> struct is_builtin_deserializable<std::string_view> : std::true_type {};
#if SIMDJSON_SUPPORTS_CHAR8_T
template<> struct is_builtin_deserializable<std::u8string_view> : std::true_type {};
#endif
template<> struct is_builtin_deserializable<ondemand::array> : std::true_type {};
template<> struct is_builtin_deserializable<ondemand::object> : std::true_type {};
template<> struct is_builtin_deserializable<ondemand::value> : std::true_type {};
template<> struct is_builtin_deserializable<ondemand::raw_json_string> : std::true_type {};
template<typename T> concept is_builtin_deserializable_v = is_builtin_deserializable<T>::value;

namespace internal {
/* Add an element to a container: first function it has in this list */
template<int N> struct priority : priority<N - 1> {};
template<> struct priority<0> {};
#define TFSJSON_SIMDJSON_ADD(PRIORITY, FUNCTION) \
    template<typename T, typename V> constexpr auto add(priority<PRIORITY>, T& x, V&& v) -> decltype(x.FUNCTION(std::move(v))) { return x.FUNCTION(std::move(v)); }
TFSJSON_SIMDJSON_ADD(6, emplace_back)
TFSJSON_SIMDJSON_ADD(5, emplace)
TFSJSON_SIMDJSON_ADD(4, push_back)
TFSJSON_SIMDJSON_ADD(3, push)
TFSJSON_SIMDJSON_ADD(2, add)
TFSJSON_SIMDJSON_ADD(1, append)
TFSJSON_SIMDJSON_ADD(0, insert)
#undef TFSJSON_SIMDJSON_ADD
}

namespace concepts {
/** Classes similar to std::optional */
template<typename T> concept optional_type = requires(std::remove_cvref_t<T> x, typename std::remove_cvref_t<T>::value_type v) {
    { x.value() } -> std::same_as<typename std::remove_cvref_t<T>::value_type&>;
    { x.value_or(v) } -> std::convertible_to<typename std::remove_cvref_t<T>::value_type>;
    { static_cast<bool>(x) } -> std::same_as<bool>;
    { x.reset() } noexcept -> std::same_as<void>;
    x.emplace(std::move(v));
};
/** Classes similar to std::unique_ptr */
template<typename T> concept smart_pointer = requires(std::remove_cvref_t<T> x) {
    { x.get() } -> std::same_as<typename std::remove_cvref_t<T>::element_type*>;
    { *x } -> std::same_as<typename std::remove_cvref_t<T>::element_type&>;
};
/** Classes similar to std::string */
template<typename T> concept constructible_from_string_view = std::is_constructible_v<T, std::string_view> && std::is_default_constructible_v<T>
    && !std::is_same_v<T, std::string_view> && !optional_type<T>;
#if SIMDJSON_SUPPORTS_CHAR8_T
/** Classes similar to std::u8string */
template<typename T> concept constructible_from_u8string_view = std::is_constructible_v<T, std::u8string_view> && std::is_default_constructible_v<T>
    && !std::is_same_v<T, std::u8string_view> && !optional_type<T> && !constructible_from_string_view<T>;
#endif
/** Classes similar to std::map, the keys being strings */
template<typename T> concept string_view_keyed_map = std::is_convertible_v<typename T::key_type, std::string_view> && !std::is_convertible_v<typename T::key_type, const char*>
    && requires(T& x, typename T::key_type key, typename T::mapped_type v) { { x.emplace(key, v) } -> std::same_as<std::pair<typename T::iterator, bool>>; };
/** Classes similar to std::vector or std::set */
template<typename T> concept appendable_containers = !std::is_const_v<T> && !string_view_keyed_map<T> && requires(T& x, typename std::remove_cvref_t<T>::value_type v) {
    internal::add(internal::priority<6>(), x, std::move(v));
    requires !requires { x = std::move(v); }; /* Else it is a string or an optional type */
};
}

/** There is a tag_invoke() for this type */
template<typename T, typename V = ondemand::value> concept custom_deserializable = tag_invocable<deserialize_tag, V&, T&>;
template<typename T, typename V = ondemand::value> concept deserializable = custom_deserializable<T, V> || is_builtin_deserializable_v<T> || concepts::optional_type<T>;
template<typename T, typename V = ondemand::value> concept nothrow_custom_deserializable = nothrow_tag_invocable<deserialize_tag, V&, T&>;
template<typename T, typename V = ondemand::value> concept nothrow_deserializable = nothrow_custom_deserializable<T, V> || is_builtin_deserializable_v<T>;
template<typename T, typename V = ondemand::value> concept nothrow_gettable = !custom_deserializable<T, V> || nothrow_custom_deserializable<T, V>;

/** Call of tag_invoke() */
inline constexpr struct deserialize_tag {
    template<typename V, typename T> requires custom_deserializable<T, V>
    simdjson_inline constexpr auto operator()(V& v, T& out) const noexcept(nothrow_custom_deserializable<T, V>) { return tag_invoke(*this, v, out); }
} deserialize{};
#define TFSJSON_SIMDJSON_NOEXCEPT(T, V) noexcept(nothrow_gettable<T, V>)

namespace internal {
/* String literal as parameter of a template */
template<size_t N> struct fixed_string {
    char text[N];
    consteval fixed_string(const char (&s)[N]) noexcept {
        for (size_t i = 0; i < N; i++) {
            text[i] = s[i];
        }
    }
    constexpr std::string_view view() const noexcept { return std::string_view(text, N - 1); }
};

/* Function or variable of object::for_each() */
template<typename Handler, typename V> struct is_nothrow_handler { enum { value = nothrow_deserializable<Handler, V> }; };
template<typename Handler, typename V> requires std::is_invocable_v<Handler&, V> struct is_nothrow_handler<Handler, V> : std::is_nothrow_invocable<Handler&, V> {};
template<typename... Handlers> inline constexpr bool are_nothrow_handlers = (is_nothrow_handler<std::remove_reference_t<Handlers>, ondemand::value>::value && ...);
template<typename Handler, typename... Args> simdjson_inline error_code call(Handler& handler, Args... args) noexcept(std::is_nothrow_invocable_v<Handler&, Args...>) {
    if constexpr (std::is_convertible_v<std::invoke_result_t<Handler&, Args...>, error_code>) {
        return handler(args...);
    }
    else {
        handler(args...);
        return SUCCESS;
    }
}
}
#else
#define TFSJSON_SIMDJSON_NOEXCEPT(T, V) noexcept
#endif

namespace internal {
/* get<T>(): functions of the API for the usual types, else tag_invoke() */
template<typename T> struct reader {
    template<typename V> static simdjson_inline error_code read(V& v, T& out) TFSJSON_SIMDJSON_NOEXCEPT(T, V) {
#if SIMDJSON_SUPPORTS_CONCEPTS
        if constexpr (custom_deserializable<T, V>) {
            return deserialize(v, out);
        }
        else
#endif
        {
            static_assert(!sizeof(T), "This type is not supported by get(). Supported types: ondemand::object, ondemand::array, ondemand::raw_json_string, std::string_view, "
                "uint64_t, int64_t, uint32_t, int32_t, uint16_t, int16_t, uint8_t, int8_t, double, float, bool, and with C++20 the types having a tag_invoke() function");
            static_cast<void>(v);
            static_cast<void>(out);
            return UNINITIALIZED;
        }
    }
};
#define TFSJSON_SIMDJSON_READER(TYPE, FUNCTION) \
    template<> struct reader<TYPE> { template<typename V> static simdjson_inline error_code read(V& v, TYPE& out) noexcept { return v.FUNCTION().get(out); } };
TFSJSON_SIMDJSON_READER(ondemand::array, get_array)
TFSJSON_SIMDJSON_READER(ondemand::object, get_object)
TFSJSON_SIMDJSON_READER(ondemand::raw_json_string, get_raw_json_string)
TFSJSON_SIMDJSON_READER(ondemand::number, get_number)
TFSJSON_SIMDJSON_READER(std::string_view, get_string)
#if SIMDJSON_SUPPORTS_CHAR8_T
TFSJSON_SIMDJSON_READER(std::u8string_view, get_u8string)
#endif
TFSJSON_SIMDJSON_READER(double, get_double)
TFSJSON_SIMDJSON_READER(float, get_float)
#if defined(__STDCPP_FLOAT32_T__)
TFSJSON_SIMDJSON_READER(std::float32_t, get_float32)
#endif
#if defined(__STDCPP_FLOAT64_T__)
TFSJSON_SIMDJSON_READER(std::float64_t, get_float64)
#endif
TFSJSON_SIMDJSON_READER(uint64_t, get_uint64)
TFSJSON_SIMDJSON_READER(int64_t, get_int64)
TFSJSON_SIMDJSON_READER(uint32_t, get_uint32)
TFSJSON_SIMDJSON_READER(int32_t, get_int32)
TFSJSON_SIMDJSON_READER(uint16_t, get_uint16)
TFSJSON_SIMDJSON_READER(int16_t, get_int16)
TFSJSON_SIMDJSON_READER(uint8_t, get_uint8)
TFSJSON_SIMDJSON_READER(int8_t, get_int8)
TFSJSON_SIMDJSON_READER(bool, get_bool)
#undef TFSJSON_SIMDJSON_READER
template<> struct reader<ondemand::value> {
    template<typename V> static simdjson_inline error_code read(V& v, ondemand::value& out) noexcept { return v.get_value().get(out); }
    static simdjson_inline error_code read(ondemand::value& v, ondemand::value& out) noexcept;
};
}

/** -------------------------------------------------------------------------
        On-Demand API
------------------------------------------------------------------------- **/

namespace ondemand {

/** Number of any type */
struct number {
    number() noexcept : type(number_type::signed_integer) { payload.signed_integer = 0; }
    number_type get_number_type() const noexcept { return type; }
    bool is_uint64() const noexcept { return type == number_type::unsigned_integer; }
    bool is_int64() const noexcept { return type == number_type::signed_integer; }
    bool is_double() const noexcept { return type == number_type::floating_point_number; }
    uint64_t get_uint64() const noexcept { return payload.unsigned_integer; }
    int64_t get_int64() const noexcept { return payload.signed_integer; }
    double get_double() const noexcept { return payload.floating_point_number; }
    operator uint64_t() const noexcept { return get_uint64(); }
    operator int64_t() const noexcept { return get_int64(); }
    operator double() const noexcept { return get_double(); }
    /** Any type converted to double */
    double as_double() const noexcept { return is_double() ? get_double() : is_int64() ? (double)get_int64() : (double)get_uint64(); }

private:
    friend struct internal::state;
    union {
        double   floating_point_number;
        int64_t  signed_integer;
        uint64_t unsigned_integer;
    } payload;
    number_type type;
};

/** String as it is in the content: escape sequences are not decoded, nothing is checked */
class raw_json_string {
public:
    simdjson_inline raw_json_string() noexcept { s.buf = nullptr; s.len = 0; s.flags = 0; }
    simdjson_inline raw_json_string(const tfsjson_string& s_) noexcept : s(internal::copy_of(s_)) {}
    /** buf is after the opening quote, there is a closing quote */
    raw_json_string(const uint8_t* buf) noexcept;

    /** After the opening quote, up to the closing quote */
    simdjson_inline const char* raw() const noexcept { return s.buf; }
    simdjson_inline char operator[](size_t i) const noexcept { return s.buf[i]; }
    /* Comparisons without decoding */
    simdjson_inline bool is_equal(std::string_view target) const noexcept { return s.len == target.size() && !std::memcmp(s.buf, target.data(), target.size()); }
    simdjson_inline bool is_equal(const char* target) const noexcept { return is_equal(std::string_view(target)); }
    simdjson_inline bool unsafe_is_equal(std::string_view target) const noexcept { return is_equal(target); }
    simdjson_inline bool unsafe_is_equal(const char* target) const noexcept { return is_equal(target); }
    simdjson_inline bool unsafe_is_equal(size_t, std::string_view target) const noexcept { return is_equal(target); }
    static bool is_free_from_unescaped_quote(std::string_view target) noexcept {
        for (size_t i = 0; i < target.size(); i++) {
            if (target[i] == '"') {
                return false;
            }
            i += target[i] == '\\';
        }
        return true;
    }
    static bool is_free_from_unescaped_quote(const char* target) noexcept { return is_free_from_unescaped_quote(std::string_view(target)); }

private:
    friend class field;
    friend class parser;
    friend std::ostream& operator<<(std::ostream& out, const raw_json_string& s);
    tfsjson_string s;
};
inline bool operator==(const raw_json_string& a, std::string_view b) noexcept { return a.is_equal(b); }
inline bool operator==(std::string_view a, const raw_json_string& b) noexcept { return b.is_equal(a); }
inline bool operator!=(const raw_json_string& a, std::string_view b) noexcept { return !a.is_equal(b); }
inline bool operator!=(std::string_view a, const raw_json_string& b) noexcept { return !b.is_equal(a); }
inline std::ostream& operator<<(std::ostream& out, const raw_json_string& s) { return out.write(s.s.buf, (std::streamsize)s.s.len); }
}

/** Result with a string in the content */
template<> struct simdjson_result<ondemand::raw_json_string> : public internal::result_base<ondemand::raw_json_string> {
    using internal::result_base<ondemand::raw_json_string>::result_base;
    simdjson_inline simdjson_result() noexcept {}
    simdjson_inline simdjson_result<const char*> raw() const noexcept { return simdjson_result<const char*>(first.raw(), second); }
    simdjson_inline char operator[](size_t i) const noexcept { return second ? 0 : first[i]; }
};

namespace ondemand {

/** Functions reading a value, common to value, document, document_reference and to the results with one of them (Self is this class) */
template<typename Self, typename Base> class value_functions : public Base {
public:
    using Base::Base;
    simdjson_inline value_functions() noexcept {}

    /* Numbers. INCORRECT_TYPE if this is another type of value or of number, it can then be read with another function */
    simdjson_inline simdjson_result<double> get_double() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(read(v, json_type::number, s));
        return finish(v, s, v.it->to_double(v, s));
    }
    /** Nearest float, not a double rounded to float */
    simdjson_inline simdjson_result<float> get_float() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(read(v, json_type::number, s));
        return finish(v, s, v.it->to_float(v, s));
    }
    simdjson_inline simdjson_result<uint64_t> get_uint64() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(read(v, json_type::number, s));
        return finish(v, s, v.it->to_uint64(v, s));
    }
    simdjson_inline simdjson_result<int64_t> get_int64() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(read(v, json_type::number, s));
        return finish(v, s, v.it->to_int64(v, s));
    }
    simdjson_inline simdjson_result<uint32_t> get_uint32() noexcept { return narrow<uint32_t>(get_uint64()); }
    simdjson_inline simdjson_result<int32_t> get_int32() noexcept { return narrow<int32_t>(get_int64()); }
    simdjson_inline simdjson_result<uint16_t> get_uint16() noexcept { return narrow<uint16_t>(get_uint64()); }
    simdjson_inline simdjson_result<int16_t> get_int16() noexcept { return narrow<int16_t>(get_int64()); }
    simdjson_inline simdjson_result<uint8_t> get_uint8() noexcept { return narrow<uint8_t>(get_uint64()); }
    simdjson_inline simdjson_result<int8_t> get_int8() noexcept { return narrow<int8_t>(get_int64()); }
#if defined(__STDCPP_FLOAT32_T__)
    simdjson_inline simdjson_result<std::float32_t> get_float32() noexcept { float x; SIMDJSON_TRY(get_float().get(x)); return static_cast<std::float32_t>(x); }
#endif
#if defined(__STDCPP_FLOAT64_T__)
    simdjson_inline simdjson_result<std::float64_t> get_float64() noexcept { double x; SIMDJSON_TRY(get_double().get(x)); return static_cast<std::float64_t>(x); }
#endif

    /* Number which is the whole content of a string */
    simdjson_inline simdjson_result<double> get_double_in_string() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(open(v));
        return finish(v, s, v.it->double_in_string(v, s));
    }
    simdjson_inline simdjson_result<float> get_float_in_string() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(open(v));
        return finish(v, s, v.it->float_in_string(v, s));
    }
    simdjson_inline simdjson_result<uint64_t> get_uint64_in_string() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(open(v));
        return finish(v, s, v.it->uint64_in_string(v, s));
    }
    simdjson_inline simdjson_result<int64_t> get_int64_in_string() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(open(v));
        return finish(v, s, v.it->int64_in_string(v, s));
    }

    /** Number with its type, BIGINT_ERROR if it is an integer out of range */
    simdjson_inline simdjson_result<number> get_number() noexcept {
        internal::place v;
        tfsjson_string s;
        number x;
        SIMDJSON_TRY(open(v));
        SIMDJSON_TRY(v.it->get_number(v, s, x));
        return finish(v, s, simdjson_result<number>(std::move(x)));
    }
    /* Type of a number, which is not read */
    simdjson_inline simdjson_result<number_type> get_number_type() noexcept {
        internal::place v;
        SIMDJSON_TRY(open(v));
        return v.it->type_of_number(v, internal::access<Self>::is_document);
    }
    simdjson_inline simdjson_result<bool> is_integer() noexcept {
        internal::place v;
        SIMDJSON_TRY(open(v));
        return v.it->is_integer(v, internal::access<Self>::is_document);
    }

    /** Decoded string, in the memory of the parser up to the next content. STRING_ERROR if it is not valid
     *  allow_replacement: a lone surrogate is replaced by U+FFFD instead of being an error */
    simdjson_inline simdjson_result<std::string_view> get_string(bool allow_replacement = false) noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(read(v, json_type::string, s));
        return finish(v, s, v.it->text(internal::copy_of(s), allow_replacement));
    }
    template<typename String> simdjson_warn_unused simdjson_inline error_code get_string(String& receiver, bool allow_replacement = false) noexcept {
        std::string_view x;
        SIMDJSON_TRY(get_string(allow_replacement).get(x));
        internal::assign(receiver, x, 0);
        return SUCCESS;
    }
#if SIMDJSON_SUPPORTS_CHAR8_T
    simdjson_inline simdjson_result<std::u8string_view> get_u8string(bool allow_replacement = false) noexcept {
        std::string_view x;
        SIMDJSON_TRY(get_string(allow_replacement).get(x));
        return std::u8string_view((const char8_t*)x.data(), x.size());
    }
#endif
    /** Same as get_string(), lone surrogates are encoded as other characters (this is not valid UTF-8) */
    simdjson_inline simdjson_result<std::string_view> get_wobbly_string() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(read(v, json_type::string, s));
        return finish(v, s, v.it->text(internal::copy_of(s), internal::state::wobbly));
    }
    /** String as it is in the content, not decoded and not checked */
    simdjson_inline simdjson_result<raw_json_string> get_raw_json_string() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(read(v, json_type::string, s));
        return finish(v, s, simdjson_result<raw_json_string>(raw_json_string(s)));
    }

    simdjson_inline simdjson_result<bool> get_bool() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(read(v, json_type::boolean, s));
        if (!TFSJSON_SIMDJSON_LIKELY(v.it->is_ended(s))) {
            return v.it->failed(v, INCORRECT_TYPE);
        }
        return finish(v, s, simdjson_result<bool>(s.len == 4));
    }
    /** INCORRECT_TYPE only if it starts as null and is not null */
    simdjson_inline simdjson_result<bool> is_null() noexcept {
        internal::place v;
        tfsjson_string s;
        SIMDJSON_TRY(open(v));
        if (TFSJSON_SIMDJSON_LIKELY(*v.start() != 'n')) {
            return simdjson_result<bool>(false);
        }
        SIMDJSON_TRY(v.it->scalar(v, json_type::null, s));
        if (!TFSJSON_SIMDJSON_LIKELY(v.it->is_ended(s))) {
            return v.it->failed(v, INCORRECT_TYPE);
        }
        return finish(v, s, simdjson_result<bool>(true));
    }

    /** Type of the value, from its first character */
    simdjson_inline simdjson_result<json_type> type() noexcept {
        internal::place v;
        SIMDJSON_TRY(open(v));
        return internal::state::type_of(v);
    }
    simdjson_inline simdjson_result<bool> is_scalar() noexcept {
        json_type x;
        SIMDJSON_TRY(type().get(x));
        return x != json_type::array && x != json_type::object;
    }
    simdjson_inline simdjson_result<bool> is_string() noexcept {
        json_type x;
        SIMDJSON_TRY(type().get(x));
        return x == json_type::string;
    }

    /* Arrays and objects */
    simdjson_inline simdjson_result<array> get_array() noexcept;
    simdjson_inline simdjson_result<object> get_object() noexcept;
    simdjson_inline simdjson_result<array_iterator> begin() noexcept;
    simdjson_inline simdjson_result<array_iterator> end() noexcept;
    simdjson_inline simdjson_result<size_t> count_elements() noexcept;
    simdjson_inline simdjson_result<size_t> count_fields() noexcept;
    simdjson_inline simdjson_result<ondemand::value> at(size_t index) noexcept;
    /* See the class object. An object already entered is not entered again: the search continues after the previous field */
    simdjson_inline simdjson_result<ondemand::value> find_field(std::string_view key) noexcept;
    simdjson_inline simdjson_result<ondemand::value> find_field(const char* key) noexcept;
    simdjson_inline simdjson_result<ondemand::value> find_field_unordered(std::string_view key) noexcept;
    simdjson_inline simdjson_result<ondemand::value> find_field_unordered(const char* key) noexcept;
    simdjson_inline simdjson_result<ondemand::value> operator[](std::string_view key) noexcept;
    simdjson_inline simdjson_result<ondemand::value> operator[](const char* key) noexcept;
    simdjson_result<ondemand::value> operator[](int) noexcept = delete;

    /** JSON text of the value */
    simdjson_inline simdjson_result<std::string_view> raw_json() noexcept;
    /** Value found with a JSON Pointer (RFC 6901), names are compared without decoding */
    simdjson_inline simdjson_result<ondemand::value> at_pointer(std::string_view json_pointer) noexcept;
    /** Value found with a JSONPath: "$.name[1]['name']" */
    simdjson_inline simdjson_result<ondemand::value> at_path(std::string_view json_path) noexcept;
    /** callback is called with each value found, "*" is for all the elements */
    template<typename Func> simdjson_inline error_code for_each_at_path_with_wildcard(std::string_view json_path, Func&& callback) noexcept;
    /** All that is in the value is checked and provided to the visitor in the same order, the current place is not changed (a document is read again from its start)
     *  Methods of the visitor return an error_code: on_object_start(), on_object_end(uint32_t), on_array_start(), on_array_end(uint32_t) (count of values), on_key(std::string_view),
     *  on_string(std::string_view), on_int64(int64_t, const char*), on_uint64(uint64_t, const char*), on_double(double, const char*) (number and place in the content), on_bool(bool), on_null() */
    template<typename Visitor> error_code visit(Visitor& visitor);
    /** Current place in the content, OUT_OF_BOUNDS at the end */
    simdjson_inline simdjson_result<const char*> current_location() const noexcept {
        internal::state* current;
        SIMDJSON_TRY(internal::access<Self>::get(static_cast<const Self&>(*this), current));
        return current->location();
    }

protected:
    /* bracket: the end of the document must be this one */
    simdjson_inline error_code open(internal::place& v, char bracket = 0) noexcept { return internal::access<Self>::open(static_cast<Self&>(*this), v, bracket); }
    simdjson_inline error_code read(internal::place& v, json_type type, tfsjson_string& s) noexcept {
        SIMDJSON_TRY(open(v));
        return v.it->scalar(v, type, s);
    }
    /* If this is a document, nothing is expected after the value */
    template<typename T> simdjson_inline simdjson_result<T> finish(const internal::place& v, const tfsjson_string& s, simdjson_result<T>&& x) noexcept {
        if (!x.error() && !internal::access<Self>::is_end(v, s.buf + (size_t)s.len + (tfsjson_type(&s) == TFSJSON_STRING))) {
            return v.it->failed(v, TRAILING_CONTENT);
        }
        return std::move(x);
    }

private:
    template<typename T, typename U> static simdjson_inline simdjson_result<T> narrow(simdjson_result<U>&& x) noexcept {
        U value;
        SIMDJSON_TRY(std::move(x).get(value));
        return simdjson_result<T>(T(value), TFSJSON_SIMDJSON_LIKELY(U(T(value)) == value) ? SUCCESS : NUMBER_OUT_OF_RANGE);
    }
};

/** Conversions with exceptions, not explicit ones for a value */
#if SIMDJSON_EXCEPTIONS
template<typename Self, typename Base> class value_conversions : public value_functions<Self, Base> {
public:
    using value_functions<Self, Base>::value_functions;
    simdjson_inline value_conversions() noexcept {}
    template<typename T> explicit simdjson_inline operator T() noexcept(false) { return static_cast<Self&>(*this).template get<T>(); }
    simdjson_inline operator array() noexcept(false);
    simdjson_inline operator object() noexcept(false);
    simdjson_inline operator uint64_t() noexcept(false) { return this->get_uint64(); }
    simdjson_inline operator int64_t() noexcept(false) { return this->get_int64(); }
    simdjson_inline operator double() noexcept(false) { return this->get_double(); }
    simdjson_inline operator std::string_view() noexcept(false) { return this->get_string(); }
    simdjson_inline operator raw_json_string() noexcept(false) { return this->get_raw_json_string(); }
    simdjson_inline operator bool() noexcept(false) { return this->get_bool(); }
};
template<typename Self, typename Base> class document_conversions : public value_functions<Self, Base> {
public:
    using value_functions<Self, Base>::value_functions;
    simdjson_inline document_conversions() noexcept {}
    template<typename T> explicit simdjson_inline operator T() noexcept(false) { return static_cast<Self&>(*this).template get<T>(); }
    simdjson_inline operator array() noexcept(false);
    simdjson_inline operator object() noexcept(false);
    simdjson_inline operator ondemand::value() noexcept(false);
    explicit simdjson_inline operator uint64_t() noexcept(false) { return this->get_uint64(); }
    explicit simdjson_inline operator int64_t() noexcept(false) { return this->get_int64(); }
    explicit simdjson_inline operator double() noexcept(false) { return this->get_double(); }
    explicit simdjson_inline operator std::string_view() noexcept(false) { return this->get_string(); }
    explicit simdjson_inline operator raw_json_string() noexcept(false) { return this->get_raw_json_string(); }
    explicit simdjson_inline operator bool() noexcept(false) { return this->get_bool(); }
};
#else
template<typename Self, typename Base> using value_conversions = value_functions<Self, Base>;
template<typename Self, typename Base> using document_conversions = value_functions<Self, Base>;
#endif

/** Value: element of an array or field of an object */
class value : public value_conversions<value, internal::place> {
public:
    simdjson_inline value() noexcept {}
    template<typename Place, internal::only_place<Place> = 0> simdjson_inline value(const Place& v) noexcept : value_conversions<value, internal::place>(v.it, v.len_level) {}

    /** Value with the type T (or the one of out). It can be specialized for other types */
    template<typename T> simdjson_inline simdjson_result<T> get() TFSJSON_SIMDJSON_NOEXCEPT(T, value) {
        static_assert(std::is_default_constructible<T>::value, "The type must be default constructible.");
        T out{};
        SIMDJSON_TRY(get<T>(out));
        return simdjson_result<T>(std::move(out));
    }
    template<typename T> simdjson_warn_unused simdjson_inline error_code get(T& out) TFSJSON_SIMDJSON_NOEXCEPT(T, value) { return internal::reader<T>::read(*this, out); }

    simdjson_inline bool is_negative() noexcept { return *start() == '-'; }
    /** From the start of the value up to the start of what follows (whitespaces included), only the bracket for an array or object */
    simdjson_inline std::string_view raw_json_token() noexcept { return it->raw_token(*this); }
    /** Levels of the current place, a value which is not yet read is a level */
    simdjson_inline int32_t current_depth() const noexcept { return it->depth(); }
};

/** Result with a value, document or document_reference */
template<typename T, typename Base> class value_result : public Base {
public:
    using Base::Base;
    simdjson_inline value_result() noexcept {}

    template<typename U> simdjson_inline simdjson_result<U> get() TFSJSON_SIMDJSON_NOEXCEPT(U, T) {
        if (TFSJSON_SIMDJSON_UNLIKELY(this->second)) {
            return this->second;
        }
        return this->first.template get<U>();
    }
    template<typename U> simdjson_warn_unused simdjson_inline error_code get(U& out) TFSJSON_SIMDJSON_NOEXCEPT(U, T) {
        if (TFSJSON_SIMDJSON_UNLIKELY(this->second)) {
            return this->second;
        }
        return this->first.template get<U>(out);
    }
    simdjson_warn_unused simdjson_inline error_code get(T& out) noexcept {
        if (TFSJSON_SIMDJSON_LIKELY(!this->second)) {
            out = std::move(this->first);
        }
        return this->second;
    }

    simdjson_inline simdjson_result<bool> is_negative() noexcept {
        if (TFSJSON_SIMDJSON_UNLIKELY(this->second)) {
            return this->second;
        }
        return simdjson_result<bool>(this->first.is_negative());
    }
    simdjson_inline simdjson_result<std::string_view> raw_json_token() noexcept {
        if (TFSJSON_SIMDJSON_UNLIKELY(this->second)) {
            return this->second;
        }
        return this->first.raw_json_token();
    }
    simdjson_inline simdjson_result<int32_t> current_depth() const noexcept {
        if (TFSJSON_SIMDJSON_UNLIKELY(this->second)) {
            return this->second;
        }
        return this->first.current_depth();
    }
};
}

namespace internal {
template<> struct access<ondemand::value> {
    enum { is_document = 0 };
    static simdjson_inline bool is_end(const place&, const char*) noexcept { return true; }
    static simdjson_inline error_code open(ondemand::value& x, place& v, char) noexcept { v.it = x.it; v.len_level = x.len_level; return SUCCESS; }
    static simdjson_inline error_code get(const ondemand::value& x, state*& it) noexcept { it = x.it; return SUCCESS; }
};
template<> struct functions<ondemand::value> {
    typedef ondemand::value_result<ondemand::value, ondemand::value_conversions<simdjson_result<ondemand::value>, result_base<ondemand::value>>> type;
};
simdjson_inline error_code reader<ondemand::value>::read(ondemand::value& v, ondemand::value& out) noexcept { out = v; return SUCCESS; }
}

namespace ondemand {

/** Common functions of array, object and results with one of them */
template<typename Self, typename Base, char Bracket> class container_functions : public Base {
public:
    using Base::Base;
    simdjson_inline container_functions() noexcept {}

    simdjson_inline simdjson_result<bool> is_empty() noexcept {
        internal::place v;
        SIMDJSON_TRY(open(v));
        return v.it->is_empty(v, Bracket);
    }
    /** Go back to the first element (loops do it when they start), false if there is no element */
    simdjson_inline simdjson_result<bool> reset() noexcept {
        internal::place v;
        bool x;
        SIMDJSON_TRY(open(v));
        SIMDJSON_TRY(v.it->is_empty(v, Bracket).get(x));
        SIMDJSON_TRY(v.it->go_to_first(v));
        return !x;
    }
    simdjson_inline simdjson_result<std::string_view> raw_json() noexcept {
        internal::place v;
        internal::text_view result;
        SIMDJSON_TRY(open(v));
        v.leave();
        SIMDJSON_TRY(v.it->raw_json(v, result));
        return std::string_view(result);
    }
    simdjson_inline simdjson_result<ondemand::value> at_pointer(std::string_view json_pointer) noexcept {
        internal::place v;
        SIMDJSON_TRY(open(v));
        if (json_pointer.empty()) {
            return INVALID_JSON_POINTER;
        }
        v.leave();
        SIMDJSON_TRY(v.it->at_pointer(v, json_pointer));
        return ondemand::value(v.it->current());
    }
    simdjson_inline simdjson_result<ondemand::value> at_path(std::string_view json_path) noexcept {
        internal::place v;
        SIMDJSON_TRY(open(v));
        v.leave();
        SIMDJSON_TRY(v.it->at_path(v, json_path));
        return ondemand::value(v.it->current());
    }
    template<typename Func> simdjson_inline error_code for_each_at_path_with_wildcard(std::string_view json_path, Func&& callback) noexcept {
        internal::place v;
        SIMDJSON_TRY(open(v));
        v.leave();
        return v.it->for_each(v, json_path, internal::get_found_value(callback));
    }

protected:
    simdjson_inline error_code open(internal::place& v) noexcept { return internal::access<Self>::open(static_cast<Self&>(*this), v, 0); }
};

template<typename Self, typename Base> class array_functions : public container_functions<Self, Base, ']'> {
public:
    using container_functions<Self, Base, ']'>::container_functions;
    simdjson_inline array_functions() noexcept {}

    simdjson_inline simdjson_result<array_iterator> begin() noexcept;
    simdjson_inline simdjson_result<array_iterator> end() noexcept;
    /** The array is read up to its end, the current place is not changed */
    simdjson_inline simdjson_result<size_t> count_elements() noexcept {
        internal::place v;
        SIMDJSON_TRY(this->open(v));
        return v.it->count(v, ']');
    }
    /** The array is read from its start, INDEX_OUT_OF_BOUNDS if there are not enough elements */
    simdjson_inline simdjson_result<ondemand::value> at(size_t index) noexcept {
        internal::place v;
        SIMDJSON_TRY(this->open(v));
        SIMDJSON_TRY(v.it->at(v, index));
        return ondemand::value(v.it->current());
    }
};

#if SIMDJSON_SUPPORTS_CONCEPTS
/** Names which are known by the compiler, see object::for_each() */
template<internal::fixed_string... Keys> class key_selector {
    static_assert(sizeof...(Keys) != 0, "At least one name is needed.");

public:
    static constexpr size_t size() noexcept { return sizeof...(Keys); }
    static constexpr std::string_view key_at(size_t i) noexcept { return std::array<std::string_view, sizeof...(Keys)>{ Keys.view()... }[i]; }
    /** Index of a name, size() if it is not in the list */
    static simdjson_inline size_t find(std::string_view name) noexcept {
        size_t i = 0;
        static_cast<void>(((name.size() == Keys.view().size() && !std::memcmp(name.data(), Keys.text, Keys.view().size()) ? true : (i++, false)) || ...));
        return i;
    }
};

/** Result of object::for_each(): first error, and count of the names which were found before it */
struct [[nodiscard]] for_each_result {
    error_code error = SUCCESS;
    size_t     matched_count = 0;
    constexpr operator error_code() const noexcept { return error; }
};
#endif

/** Place in an object, see get_current_position() */
class object_position {
public:
    object_position() noexcept : len(0), level(0), flags(0) {}

private:
    template<typename Self, typename Base> friend class object_functions;
    unsigned len;
    unsigned level;
    unsigned flags;
};

template<typename Self, typename Base> class object_functions : public container_functions<Self, Base, '}'> {
public:
    using container_functions<Self, Base, '}'>::container_functions;
    simdjson_inline object_functions() noexcept {}

    simdjson_inline simdjson_result<object_iterator> begin() noexcept;
    simdjson_inline simdjson_result<object_iterator> end() noexcept;
    /** The object is read up to its end, the current place is not changed */
    simdjson_inline simdjson_result<size_t> count_fields() noexcept {
        internal::place v;
        SIMDJSON_TRY(this->open(v));
        return v.it->count(v, '}');
    }
    /* Names are compared without decoding, NO_SUCH_FIELD if there is no such field */
    /** Search after the previous field, up to the end of the object: the fields must be requested in the same order */
    simdjson_inline simdjson_result<ondemand::value> find_field(std::string_view key) noexcept {
        internal::place v;
        SIMDJSON_TRY(this->open(v));
        SIMDJSON_TRY(v.it->find(v, key));
        return ondemand::value(v.it->current());
    }
    /** Search after the previous field, then from the start of the object */
    simdjson_inline simdjson_result<ondemand::value> find_field_unordered(std::string_view key) noexcept {
        internal::place v;
        SIMDJSON_TRY(this->open(v));
        SIMDJSON_TRY(v.it->find_unordered(v, key));
        return ondemand::value(v.it->current());
    }
    simdjson_inline simdjson_result<ondemand::value> operator[](std::string_view key) noexcept { return find_field_unordered(key); }
#if SIMDJSON_SUPPORTS_CONCEPTS
    /** The object is read only once, from its start and up to the last requested name. If a name is there several times, only the first one is used
     *  Selector: key_selector<"a", "b">. Func: called with the index of the name and the value, it may return an error */
    template<typename Selector, typename Func> requires std::is_invocable_v<Func&, size_t, ondemand::value>
    for_each_result for_each(Func&& func) noexcept(std::is_nothrow_invocable_v<Func&, size_t, ondemand::value>);
    /** Same with for each name either a variable which receives the value, or a function called with the value */
    template<typename Selector, typename... Handlers> requires(Selector::size() == sizeof...(Handlers) && (!std::is_invocable_v<Handlers&, size_t, ondemand::value> && ...))
    for_each_result for_each(Handlers&&... handlers) noexcept(internal::are_nothrow_handlers<Handlers...>);
    /** Same with the list of names: for_each<"a", "b">(a, b) */
    template<internal::fixed_string... Keys, typename... Handlers> requires(sizeof...(Keys) == sizeof...(Handlers))
    for_each_result for_each(Handlers&&... handlers) noexcept(internal::are_nothrow_handlers<Handlers...>) {
        return this->template for_each<key_selector<Keys...>>(std::forward<Handlers>(handlers)...);
    }
#endif

    /** For going back to the current place later with revert_position() */
    simdjson_inline object_position get_current_position() const noexcept {
        object_position x;
        internal::state* it;
        if (!internal::access<Self>::get(static_cast<const Self&>(*this), it)) {
            x.len = it->position();
            x.level = it->p.depth;
            x.flags = it->p.flags;
        }
        return x;
    }
    simdjson_inline error_code revert_position(object_position x) noexcept {
        internal::place v;
        SIMDJSON_TRY(this->open(v));
        v.it->move(x.len, x.level, x.flags);
        return v.it->error;
    }
};

#if SIMDJSON_SUPPORTS_CONCEPTS
#define TFSJSON_SIMDJSON_GET(CLASS) \
    template<typename T> simdjson_inline error_code get(T& out) TFSJSON_SIMDJSON_NOEXCEPT(T, CLASS) { return deserialize(*this, out); } \
    template<typename T> simdjson_inline simdjson_result<T> get() TFSJSON_SIMDJSON_NOEXCEPT(T, CLASS) { T out{}; SIMDJSON_TRY(get<T>(out)); return simdjson_result<T>(std::move(out)); }
#else
#define TFSJSON_SIMDJSON_GET(CLASS)
#endif

/** Array: loop on its elements with "for (auto x : array)", they are results with a value */
class array : public array_functions<array, internal::place> {
public:
    simdjson_inline array() noexcept {}
    template<typename Place, internal::only_place<Place> = 0> simdjson_inline array(const Place& v) noexcept : array_functions<array, internal::place>(v.it, v.len_level) {}
    TFSJSON_SIMDJSON_GET(array)
};

/** Object: loop on its fields with "for (auto x : object)", they are results with a field */
class object : public object_functions<object, internal::place> {
public:
    simdjson_inline object() noexcept {}
    template<typename Place, internal::only_place<Place> = 0> simdjson_inline object(const Place& v) noexcept : object_functions<object, internal::place>(v.it, v.len_level) {}
    TFSJSON_SIMDJSON_GET(object)
};
#undef TFSJSON_SIMDJSON_GET

/** Result with an array or object */
template<typename T, typename Base> class container_result : public Base {
public:
    using Base::Base;
    simdjson_inline container_result() noexcept {}
#if SIMDJSON_SUPPORTS_CONCEPTS
    template<typename U> simdjson_inline simdjson_result<U> get() TFSJSON_SIMDJSON_NOEXCEPT(U, T) {
        if (this->second) {
            return this->second;
        }
        if constexpr (std::is_same_v<U, T>) {
            return simdjson_result<T>(T(this->first));
        }
        else {
            return this->first.template get<U>();
        }
    }
    template<typename U> simdjson_warn_unused simdjson_inline error_code get(U& out) TFSJSON_SIMDJSON_NOEXCEPT(U, T) {
        if (this->second) {
            return this->second;
        }
        if constexpr (std::is_same_v<U, T>) {
            out = this->first;
            return SUCCESS;
        }
        else {
            return this->first.template get<U>(out);
        }
    }
#endif
};
}

namespace internal {
template<typename T> struct access_container {
    enum { is_document = 0 };
    static simdjson_inline error_code open(T& x, place& v, char) noexcept { v.it = x.it; v.len_level = x.len_level; return SUCCESS; }
    static simdjson_inline error_code get(const T& x, state*& it) noexcept { it = x.it; return SUCCESS; }
};
template<> struct access<ondemand::array> : access_container<ondemand::array> {};
template<> struct access<ondemand::object> : access_container<ondemand::object> {};
template<> struct functions<ondemand::array> {
    typedef ondemand::container_result<ondemand::array, ondemand::array_functions<simdjson_result<ondemand::array>, result_base<ondemand::array>>> type;
};
template<> struct functions<ondemand::object> {
    typedef ondemand::container_result<ondemand::object, ondemand::object_functions<simdjson_result<ondemand::object>, result_base<ondemand::object>>> type;
};
}

namespace ondemand {

/** Field of an object: name and value */
class field : public std::pair<raw_json_string, ondemand::value> {
public:
    simdjson_inline field() noexcept {}
    simdjson_inline field(const tfsjson_string& key, const internal::place& v) noexcept : std::pair<raw_json_string, ondemand::value>(raw_json_string(key), ondemand::value(v)) {}

    /** Decoded name, see value::get_string() */
    simdjson_inline simdjson_result<std::string_view> unescaped_key(bool allow_replacement = false) noexcept { return second.it->text(first.s, allow_replacement); }
    template<typename String> simdjson_warn_unused simdjson_inline error_code unescaped_key(String& receiver, bool allow_replacement = false) noexcept {
        std::string_view x;
        SIMDJSON_TRY(unescaped_key(allow_replacement).get(x));
        internal::assign(receiver, x, 0);
        return SUCCESS;
    }
    /** Name as it is in the content */
    simdjson_inline raw_json_string key() const noexcept { return first; }
    simdjson_inline std::string_view escaped_key() const noexcept { return std::string_view(first.s.buf, (size_t)first.s.len); }
    /** Same with the quotes and what is before the colon */
    std::string_view key_raw_json_token() const noexcept {
        const char* last = second.start();
        while (*--last != ':') {
        }
        return std::string_view(first.s.buf - 1, (size_t)(last - first.s.buf) + 1);
    }
#if SIMDJSON_SUPPORTS_CHAR8_T
    simdjson_inline simdjson_result<std::u8string_view> unescaped_u8key(bool allow_replacement = false) noexcept {
        std::string_view x;
        SIMDJSON_TRY(unescaped_key(allow_replacement).get(x));
        return std::u8string_view((const char8_t*)x.data(), x.size());
    }
    simdjson_inline std::u8string_view escaped_u8key() const noexcept { return std::u8string_view((const char8_t*)first.s.buf, (size_t)first.s.len); }
#endif
    simdjson_inline ondemand::value& value() & noexcept { return second; }
    simdjson_inline ondemand::value value() && noexcept { return second; }
};
}

/** Result with a field of an object */
template<> struct simdjson_result<ondemand::field> : public internal::result_base<ondemand::field> {
    using internal::result_base<ondemand::field>::result_base;
    simdjson_inline simdjson_result() noexcept {}
    simdjson_inline simdjson_result<std::string_view> unescaped_key(bool allow_replacement = false) noexcept {
        if (TFSJSON_SIMDJSON_UNLIKELY(second)) {
            return second;
        }
        return first.unescaped_key(allow_replacement);
    }
    template<typename String> simdjson_warn_unused simdjson_inline error_code unescaped_key(String& receiver, bool allow_replacement = false) noexcept {
        return second ? second : first.unescaped_key(receiver, allow_replacement);
    }
    simdjson_inline simdjson_result<ondemand::raw_json_string> key() noexcept { return simdjson_result<ondemand::raw_json_string>(first.key(), second); }
    simdjson_inline simdjson_result<std::string_view> escaped_key() noexcept { return simdjson_result<std::string_view>(first.escaped_key(), second); }
    simdjson_inline simdjson_result<std::string_view> key_raw_json_token() noexcept { return simdjson_result<std::string_view>(second ? std::string_view() : first.key_raw_json_token(), second); }
#if SIMDJSON_SUPPORTS_CHAR8_T
    simdjson_inline simdjson_result<std::u8string_view> unescaped_u8key(bool allow_replacement = false) noexcept {
        if (TFSJSON_SIMDJSON_UNLIKELY(second)) {
            return second;
        }
        return first.unescaped_u8key(allow_replacement);
    }
    simdjson_inline simdjson_result<std::u8string_view> escaped_u8key() noexcept { return simdjson_result<std::u8string_view>(first.escaped_u8key(), second); }
#endif
    simdjson_inline simdjson_result<ondemand::value> value() noexcept { return simdjson_result<ondemand::value>(ondemand::value(first.value()), second); }
};

namespace ondemand {

/** Loop on the elements of an array: there is at most one error, at the end */
class array_iterator {
public:
    typedef std::input_iterator_tag iterator_category;
    typedef simdjson_result<ondemand::value> value_type;
    typedef std::ptrdiff_t difference_type;
    typedef void pointer;
    typedef value_type reference;

    simdjson_inline array_iterator() noexcept : it(nullptr), level(0), status(internal::state::finished) {}
    simdjson_inline array_iterator(const internal::place& v) noexcept : it(v.it), level(v.level()), status(it->next(level, ']')) {}
    explicit simdjson_inline array_iterator(error_code e) noexcept : it(nullptr), level(0), status(e) {}

    simdjson_inline simdjson_result<ondemand::value> operator*() noexcept {
        if (!TFSJSON_SIMDJSON_LIKELY(!status)) {
            return error_code(status);
        }
        return ondemand::value(internal::place(it, it->position(), level));
    }
    simdjson_inline array_iterator& operator++() noexcept { status = TFSJSON_SIMDJSON_LIKELY(!status) ? it->next(level, ']') : (int)internal::state::finished; return *this; }
    simdjson_inline bool operator==(const array_iterator&) const noexcept { return at_end(); }
    simdjson_inline bool operator!=(const array_iterator&) const noexcept { return !at_end(); }
    simdjson_inline bool at_end() const noexcept { return status == internal::state::finished; }

protected:
    internal::state* it;
    unsigned         level;
    int              status;    /* Error of the current element, or finished */
};

/** Loop on the fields of an object: there is at most one error, at the end */
class object_iterator {
public:
    typedef std::input_iterator_tag iterator_category;
    typedef simdjson_result<field> value_type;
    typedef std::ptrdiff_t difference_type;
    typedef void pointer;
    typedef value_type reference;

    simdjson_inline object_iterator() noexcept : it(nullptr), level(0), status(internal::state::finished) {}
    simdjson_inline object_iterator(const internal::place& v) noexcept : it(v.it), level(v.level()), status(it->next(level, '}')) {}
    explicit simdjson_inline object_iterator(error_code e) noexcept : it(nullptr), level(0), status(e) {}

    simdjson_inline simdjson_result<field> operator*() noexcept {
        if (!TFSJSON_SIMDJSON_LIKELY(!status)) {
            return error_code(status);
        }
        return field(it->n, internal::place(it, it->position(), level));
    }
    simdjson_inline object_iterator& operator++() noexcept { status = TFSJSON_SIMDJSON_LIKELY(!status) ? it->next(level, '}') : (int)internal::state::finished; return *this; }
    simdjson_inline bool operator==(const object_iterator&) const noexcept { return at_end(); }
    simdjson_inline bool operator!=(const object_iterator&) const noexcept { return !at_end(); }
    simdjson_inline bool at_end() const noexcept { return status == internal::state::finished; }

protected:
    internal::state* it;
    unsigned         level;
    int              status;    /* Error of the current field, or finished */
};

/** Result with an iterator: the error is the one of the iterator */
template<typename Iterator> class iterator_result : public Iterator {
public:
    simdjson_inline iterator_result() noexcept {}
    simdjson_inline iterator_result(error_code e) noexcept : Iterator(e) {}
    simdjson_inline iterator_result(Iterator&& x) noexcept : Iterator(x) {}
    simdjson_inline error_code error() const noexcept { return this->at_end() ? SUCCESS : error_code(this->status); }
    simdjson_inline bool has_value() const noexcept { return !error(); }
    simdjson_warn_unused simdjson_inline error_code get(Iterator& x) && noexcept {
        if (!error()) {
            x = *this;
        }
        return error();
    }
    simdjson_inline Iterator& value_unsafe() noexcept { return *this; }
#if SIMDJSON_EXCEPTIONS
    simdjson_inline Iterator& value() noexcept(false) {
        if (error()) {
            throw simdjson_error(error());
        }
        return *this;
    }
#endif
};
}
template<> struct simdjson_result<ondemand::array_iterator> : public ondemand::iterator_result<ondemand::array_iterator> {
    using ondemand::iterator_result<ondemand::array_iterator>::iterator_result;
    simdjson_inline simdjson_result() noexcept {}
};
template<> struct simdjson_result<ondemand::object_iterator> : public ondemand::iterator_result<ondemand::object_iterator> {
    using ondemand::iterator_result<ondemand::object_iterator>::iterator_result;
    simdjson_inline simdjson_result() noexcept {}
};

namespace ondemand {

template<typename Self, typename Base> simdjson_inline simdjson_result<array_iterator> array_functions<Self, Base>::begin() noexcept {
    internal::place v;
    SIMDJSON_TRY(this->open(v));
    SIMDJSON_TRY(v.it->go_to_first(v));
    return array_iterator(v);
}
template<typename Self, typename Base> simdjson_inline simdjson_result<array_iterator> array_functions<Self, Base>::end() noexcept { return array_iterator(); }
template<typename Self, typename Base> simdjson_inline simdjson_result<object_iterator> object_functions<Self, Base>::begin() noexcept {
    internal::place v;
    SIMDJSON_TRY(this->open(v));
    SIMDJSON_TRY(v.it->go_to_first(v));
    return object_iterator(v);
}
template<typename Self, typename Base> simdjson_inline simdjson_result<object_iterator> object_functions<Self, Base>::end() noexcept { return object_iterator(); }
#if SIMDJSON_SUPPORTS_CONCEPTS
template<typename Self, typename Base> template<typename Selector, typename Func> requires std::is_invocable_v<Func&, size_t, ondemand::value>
for_each_result object_functions<Self, Base>::for_each(Func&& func) noexcept(std::is_nothrow_invocable_v<Func&, size_t, ondemand::value>) {
    for_each_result result;
    bool is_found[Selector::size()] = {};
    for (auto x : *this) {
        field f;
        if ((result.error = std::move(x).get(f))) {
            break;
        }
        const size_t i = Selector::find(f.escaped_key());
        if (i < Selector::size() && !is_found[i]) {
            is_found[i] = true;
            if ((result.error = internal::call(func, i, f.value())) || ++result.matched_count == Selector::size()) {
                break;
            }
        }
    }
    return result;
}
template<typename Self, typename Base> template<typename Selector, typename... Handlers> requires(Selector::size() == sizeof...(Handlers) && (!std::is_invocable_v<Handlers&, size_t, ondemand::value> && ...))
for_each_result object_functions<Self, Base>::for_each(Handlers&&... handlers) noexcept(internal::are_nothrow_handlers<Handlers...>) {
    return this->template for_each<Selector>([&](size_t i, ondemand::value v) noexcept(internal::are_nothrow_handlers<Handlers...>) {
        error_code result = SUCCESS;
        const auto handle = [&](auto& handler) {
            if constexpr (std::is_invocable_v<decltype(handler), ondemand::value>) {
                result = internal::call(handler, v);
            }
            else {
                result = v.get(handler);
            }
        };
        static_cast<void>(((i-- ? false : (handle(handlers), true)) || ...));
        return result;
    });
}
#endif

/* Functions of a value which need the classes above */
template<typename Self, typename Base> simdjson_inline simdjson_result<array> value_functions<Self, Base>::get_array() noexcept {
    internal::place v;
    SIMDJSON_TRY(open(v, ']'));
    SIMDJSON_TRY(v.it->enter(v, '['));
    return array(v);
}
template<typename Self, typename Base> simdjson_inline simdjson_result<object> value_functions<Self, Base>::get_object() noexcept {
    internal::place v;
    SIMDJSON_TRY(open(v, '}'));
    SIMDJSON_TRY(v.it->enter(v, '{'));
    return object(v);
}
template<typename Self, typename Base> simdjson_inline simdjson_result<array_iterator> value_functions<Self, Base>::begin() noexcept { return get_array().begin(); }
template<typename Self, typename Base> simdjson_inline simdjson_result<array_iterator> value_functions<Self, Base>::end() noexcept { return array_iterator(); }
template<typename Self, typename Base> simdjson_inline simdjson_result<size_t> value_functions<Self, Base>::count_elements() noexcept { return get_array().count_elements(); }
template<typename Self, typename Base> simdjson_inline simdjson_result<size_t> value_functions<Self, Base>::count_fields() noexcept { return get_object().count_fields(); }
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::at(size_t index) noexcept { return get_array().at(index); }
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::find_field(std::string_view key) noexcept { return get_object().find_field(key); }
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::find_field(const char* key) noexcept { return get_object().find_field(key); }
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::find_field_unordered(std::string_view key) noexcept { return get_object().find_field_unordered(key); }
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::find_field_unordered(const char* key) noexcept { return get_object().find_field_unordered(key); }
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::operator[](std::string_view key) noexcept { return get_object().find_field_unordered(key); }
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::operator[](const char* key) noexcept { return get_object().find_field_unordered(key); }
template<typename Self, typename Base> simdjson_inline simdjson_result<std::string_view> value_functions<Self, Base>::raw_json() noexcept {
    internal::place v;
    internal::text_view result;
    SIMDJSON_TRY(open(v));
    SIMDJSON_TRY(v.it->raw_json(v, result));
    return std::string_view(result);
}
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::at_pointer(std::string_view json_pointer) noexcept {
    internal::place v;
    SIMDJSON_TRY(open(v));
    if (json_pointer.empty()) {
        return static_cast<Self&>(*this).template get<ondemand::value>();
    }
    SIMDJSON_TRY(v.it->at_pointer(v, json_pointer));
    return ondemand::value(v.it->current());
}
template<typename Self, typename Base> simdjson_inline simdjson_result<ondemand::value> value_functions<Self, Base>::at_path(std::string_view json_path) noexcept {
    internal::place v;
    SIMDJSON_TRY(open(v));
    if (json_path.empty() || json_path == "$") {
        return static_cast<Self&>(*this).template get<ondemand::value>();
    }
    SIMDJSON_TRY(v.it->at_path(v, json_path));
    return ondemand::value(v.it->current());
}
template<typename Self, typename Base> template<typename Func>
simdjson_inline error_code value_functions<Self, Base>::for_each_at_path_with_wildcard(std::string_view json_path, Func&& callback) noexcept {
    internal::place v;
    SIMDJSON_TRY(open(v));
    return v.it->for_each(v, json_path, internal::get_found_value(callback));
}
#if SIMDJSON_EXCEPTIONS
template<typename Self, typename Base> simdjson_inline value_conversions<Self, Base>::operator array() noexcept(false) { return this->get_array(); }
template<typename Self, typename Base> simdjson_inline value_conversions<Self, Base>::operator object() noexcept(false) { return this->get_object(); }
template<typename Self, typename Base> simdjson_inline document_conversions<Self, Base>::operator array() noexcept(false) { return this->get_array(); }
template<typename Self, typename Base> simdjson_inline document_conversions<Self, Base>::operator object() noexcept(false) { return this->get_object(); }
template<typename Self, typename Base> simdjson_inline document_conversions<Self, Base>::operator ondemand::value() noexcept(false) { return static_cast<Self&>(*this).get_value(); }
#endif
}

/** -------------------------------------------------------------------------
        Document
------------------------------------------------------------------------- **/

namespace internal {
/* What is in a document */
struct state_pointer {
    state* it;
    simdjson_inline state_pointer() noexcept : it(nullptr) {}
    explicit simdjson_inline state_pointer(state* it_) noexcept : it(it_) {}
    error_code check() const noexcept { return it ? it->error : UNINITIALIZED; }
};
}

namespace ondemand {

/** Document: its value is read with the same functions as for a value. It is valid as long as the parser and the content, and up to the next content */
class document : public document_conversions<document, internal::state_pointer> {
public:
    simdjson_inline document() noexcept {}
    explicit simdjson_inline document(internal::state* it_) noexcept : document_conversions<document, internal::state_pointer>(it_) {}
    simdjson_inline document(document&& other) noexcept : document_conversions<document, internal::state_pointer>(other.it) { other.it = nullptr; }
    simdjson_inline document& operator=(document&& other) noexcept { it = other.it; other.it = nullptr; return *this; }
    document(const document&) = delete;
    document& operator=(const document&) = delete;

    /** See value::get() */
    template<typename T> simdjson_inline simdjson_result<T> get() & TFSJSON_SIMDJSON_NOEXCEPT(T, document) {
        static_assert(std::is_default_constructible<T>::value, "The type must be default constructible.");
        T out{};
        SIMDJSON_TRY(get<T>(out));
        return simdjson_result<T>(std::move(out));
    }
    template<typename T> simdjson_inline simdjson_result<T> get() && TFSJSON_SIMDJSON_NOEXCEPT(T, document) { return static_cast<document&>(*this).get<T>(); }
    template<typename T> simdjson_warn_unused simdjson_inline error_code get(T& out) & TFSJSON_SIMDJSON_NOEXCEPT(T, document) { return internal::reader<T>::read(*this, out); }
    template<typename T> simdjson_warn_unused simdjson_inline error_code get(T& out) && TFSJSON_SIMDJSON_NOEXCEPT(T, document) { return static_cast<document&>(*this).get<T>(out); }
    /** Value of the document if it is an array or object, else SCALAR_DOCUMENT_AS_VALUE */
    simdjson_result<ondemand::value> get_value() noexcept;

    simdjson_inline bool is_negative() noexcept { return it && *it->root_place().start() == '-'; }
    simdjson_result<std::string_view> raw_json_token() noexcept {
        SIMDJSON_TRY(check());
        return std::string_view(it->raw_token(it->root_place()));
    }
    simdjson_inline int32_t current_depth() const noexcept { return it ? it->depth() : 0; }

    /** Go back to the start of the document. This is not needed for reading again an array or an object */
    void rewind() noexcept { if (it) { it->rewind(); } }
    /** Read the whole document and check everything, then go back to its start */
    simdjson_warn_unused error_code validate() noexcept;
    /** Is the whole document read, without error? */
    bool at_end() const noexcept { return it && it->is_finished(); }
    /** false after an error due to the format of the content: nothing more can be read */
    bool is_alive() noexcept { return it && !it->error; }
    std::string to_debug_string() noexcept;
};

/** Document of a document_stream, or reference to any document. A document which is a number, string or literal may be followed by something else */
class document_reference : public document_conversions<document_reference, internal::state_pointer> {
public:
    simdjson_inline document_reference() noexcept : doc(nullptr) {}
    simdjson_inline document_reference(document& d) noexcept : document_conversions<document_reference, internal::state_pointer>(d.it), doc(&d) {}

    template<typename T> simdjson_inline simdjson_result<T> get() & TFSJSON_SIMDJSON_NOEXCEPT(T, document_reference) {
        static_assert(std::is_default_constructible<T>::value, "The type must be default constructible.");
        T out{};
        SIMDJSON_TRY(get<T>(out));
        return simdjson_result<T>(std::move(out));
    }
    template<typename T> simdjson_inline simdjson_result<T> get() && TFSJSON_SIMDJSON_NOEXCEPT(T, document_reference) { return static_cast<document_reference&>(*this).get<T>(); }
    template<typename T> simdjson_warn_unused simdjson_inline error_code get(T& out) & TFSJSON_SIMDJSON_NOEXCEPT(T, document_reference) { return internal::reader<T>::read(*this, out); }
    template<typename T> simdjson_warn_unused simdjson_inline error_code get(T& out) && TFSJSON_SIMDJSON_NOEXCEPT(T, document_reference) { return static_cast<document_reference&>(*this).get<T>(out); }
    simdjson_result<ondemand::value> get_value() noexcept { return doc->get_value(); }
    simdjson_inline bool is_negative() noexcept { return doc->is_negative(); }
    simdjson_result<std::string_view> raw_json_token() noexcept { return doc->raw_json_token(); }
    simdjson_inline int32_t current_depth() const noexcept { return doc->current_depth(); }
    void rewind() noexcept { doc->rewind(); }
    simdjson_warn_unused error_code validate() noexcept { return doc->validate(); }
    simdjson_inline operator document&() const noexcept { return *doc; }

private:
    document* doc;
};

/** Result with a document or document_reference */
template<typename T> class document_result : public value_result<T, document_conversions<simdjson_result<T>, internal::result_base<T>>> {
public:
    using value_result<T, document_conversions<simdjson_result<T>, internal::result_base<T>>>::value_result;
    simdjson_inline document_result() noexcept {}
    simdjson_result<ondemand::value> get_value() noexcept {
        if (this->second) {
            return this->second;
        }
        return this->first.get_value();
    }
    error_code rewind() noexcept {
        if (!this->second) {
            this->first.rewind();
        }
        return this->second;
    }
    simdjson_warn_unused error_code validate() noexcept { return this->second ? this->second : this->first.validate(); }
    bool at_end() const noexcept { return !this->second && this->first.at_end(); }
    bool is_alive() noexcept { return !this->second && this->first.is_alive(); }
};
}

namespace internal {
template<> struct access<ondemand::document> {
    enum { is_document = 1 };
    static simdjson_inline bool is_end(const place& v, const char* p) noexcept { return p == v.it->end; }
    static simdjson_inline error_code open(state_pointer& x, place& v, char bracket) noexcept {
        SIMDJSON_TRY(x.check());
        v = x.it->root_place();
        return TFSJSON_SIMDJSON_UNLIKELY(bracket && x.it->end[-1] != bracket && *v.start() == bracket - 2) ? x.it->unclosed() : SUCCESS;
    }
    static simdjson_inline error_code get(const state_pointer& x, state*& it) noexcept { it = x.it; return it ? SUCCESS : UNINITIALIZED; }
};
template<> struct access<ondemand::document_reference> : access<ondemand::document> {
    enum { is_document = 0 };
    static simdjson_inline bool is_end(const place&, const char*) noexcept { return true; }
};
template<> struct functions<ondemand::document> { typedef ondemand::document_result<ondemand::document> type; };
template<> struct functions<ondemand::document_reference> { typedef ondemand::document_result<ondemand::document_reference> type; };
}

/** -------------------------------------------------------------------------
        Parser
------------------------------------------------------------------------- **/

/** What is between the documents of a stream */
enum class stream_format {
    whitespace_delimited,   /* Optional whitespaces */
    json_sequence,          /* RFC 7464: each document is after a record separator (0x1E) */
    comma_delimited,        /* Comma */
    comma_delimited_array,  /* Same, the whole stream is between "[" and "]" */
    newline_delimited       /* Line feed */
};

namespace ondemand {

constexpr size_t DEFAULT_BATCH_SIZE = 1000000;
constexpr size_t MINIMAL_BATCH_SIZE = 32;

/** Several documents, one after the other */
class document_stream {
public:
    simdjson_inline document_stream() noexcept : owner(nullptr), buf(nullptr), len(0), batch_size(0), format(stream_format::whitespace_delimited), start(0), size(0), truncated(0), last_error(UNINITIALIZED), is_finished(true) {}
    document_stream(document_stream&&) noexcept = default;
    document_stream& operator=(document_stream&&) noexcept = default;

    size_t size_in_bytes() const noexcept { return len; }
    /** After the loop: size of the last document if it is not complete, it was then not provided */
    size_t truncated_bytes() const noexcept { return truncated; }

    class iterator {
    public:
        typedef simdjson_result<document_reference> value_type;
        typedef simdjson_result<document_reference> reference;
        typedef std::ptrdiff_t difference_type;
        typedef void pointer;
        typedef std::input_iterator_tag iterator_category;

        simdjson_inline iterator() noexcept : stream(nullptr), is_finished(true) {}
        simdjson_inline reference operator*() noexcept {
            if (stream->last_error) {
                return stream->last_error;
            }
            return document_reference(stream->doc);
        }
        iterator& operator++() noexcept;
        bool operator==(const iterator& other) const noexcept { return is_finished == other.is_finished; }
        bool operator!=(const iterator& other) const noexcept { return is_finished != other.is_finished; }
        bool at_end() const noexcept { return is_finished; }
        /** Position of the current document */
        size_t current_index() const noexcept { return stream->start; }
        /** Text of the current document */
        std::string_view source() const noexcept { return std::string_view(stream->buf + stream->start, stream->size); }
        error_code error() const noexcept { return stream->last_error; }

    private:
        friend class document_stream;
        iterator(document_stream* s) noexcept : stream(s), is_finished(s->is_finished) {}
        document_stream* stream;
        bool             is_finished;
    };
    iterator begin() noexcept;
    iterator end() noexcept { return iterator(); }

private:
    friend class parser;
    document_stream(parser& owner_, const char* buf_, size_t len_, size_t batch_size_, stream_format format_) noexcept;
    void next() noexcept;

    parser*       owner;
    const char*   buf;
    size_t        len;
    size_t        batch_size;
    stream_format format;
    size_t        start;        /* Current document */
    size_t        size;
    size_t        truncated;
    error_code    last_error;
    bool          is_finished;
    document      doc;
};

/** Parser: its memory is used for the next documents, it can be used by one thread at the same time and for one document at the same time */
class parser {
public:
    explicit parser(size_t max_capacity = SIMDJSON_MAXSIZE_BYTES) noexcept : threaded(false), size(0), max_size(max_capacity), depth(DEFAULT_MAX_DEPTH), memory_allocator(nullptr) {}
    parser(parser&&) noexcept = default;
    parser& operator=(parser&&) noexcept = default;
    parser(const parser&) = delete;
    parser& operator=(const parser&) = delete;

    /** Start to read a content, which must be valid up to the end of the use of the document. Only its start is checked, the rest is checked when it is read */
    simdjson_warn_unused simdjson_result<document> iterate(const char* json, size_t len, size_t capacity) noexcept;
    simdjson_warn_unused simdjson_result<document> iterate(const uint8_t* json, size_t len, size_t capacity) noexcept { return iterate((const char*)json, len, capacity); }
    simdjson_warn_unused simdjson_result<document> iterate(padded_string_view json) noexcept { return iterate(json.data(), json.size(), json.capacity()); }
    simdjson_warn_unused simdjson_result<document> iterate(std::string_view json, size_t capacity) noexcept { return iterate(json.data(), json.size(), capacity); }
    simdjson_warn_unused simdjson_result<document> iterate(const std::string& json) noexcept { return iterate(json.data(), json.size(), json.size()); }
    simdjson_warn_unused simdjson_result<document> iterate(std::string& json) noexcept { return iterate(json.data(), json.size(), json.size()); }
    simdjson_warn_unused simdjson_result<document> iterate(const simdjson_result<padded_string>& json) noexcept;
    simdjson_warn_unused simdjson_result<document> iterate(const simdjson_result<padded_string_view>& json) noexcept;
    simdjson_warn_unused simdjson_result<document> iterate(padded_string&& json) noexcept = delete;

    /** All the content in a single call, see value::visit() */
    template<typename Visitor> error_code visit(padded_string_view json, Visitor& visitor);
    static constexpr size_t MAX_ONE_PASS_VISIT = 32; /* Same as simdjson, not used */

    /** Several documents in the same content. batch_size is the maximum size of a document */
    simdjson_result<document_stream> iterate_many(const char* buf, size_t len, size_t batch_size, stream_format format) noexcept;
    simdjson_result<document_stream> iterate_many(const uint8_t* buf, size_t len, size_t batch_size, stream_format format) noexcept { return iterate_many((const char*)buf, len, batch_size, format); }
    simdjson_result<document_stream> iterate_many(padded_string_view s, size_t batch_size, stream_format format) noexcept { return iterate_many(s.data(), s.size(), batch_size, format); }
    simdjson_result<document_stream> iterate_many(const std::string& s, size_t batch_size, stream_format format) noexcept { return iterate_many(s.data(), s.size(), batch_size, format); }
    simdjson_result<document_stream> iterate_many(std::string& s, size_t batch_size, stream_format format) noexcept { return iterate_many(s.data(), s.size(), batch_size, format); }
    simdjson_result<document_stream> iterate_many(const padded_string& s, size_t batch_size, stream_format format) noexcept { return iterate_many(s.data(), s.size(), batch_size, format); }
    simdjson_result<document_stream> iterate_many(const char* buf, size_t len, size_t batch_size = DEFAULT_BATCH_SIZE) noexcept { return iterate_many(buf, len, batch_size, stream_format::whitespace_delimited); }
    simdjson_result<document_stream> iterate_many(const uint8_t* buf, size_t len, size_t batch_size = DEFAULT_BATCH_SIZE) noexcept { return iterate_many((const char*)buf, len, batch_size); }
    simdjson_result<document_stream> iterate_many(padded_string_view s, size_t batch_size = DEFAULT_BATCH_SIZE) noexcept { return iterate_many(s.data(), s.size(), batch_size); }
    simdjson_result<document_stream> iterate_many(const std::string& s, size_t batch_size = DEFAULT_BATCH_SIZE) noexcept { return iterate_many(s.data(), s.size(), batch_size); }
    simdjson_result<document_stream> iterate_many(std::string& s, size_t batch_size = DEFAULT_BATCH_SIZE) noexcept { return iterate_many(s.data(), s.size(), batch_size); }
    simdjson_result<document_stream> iterate_many(const padded_string& s, size_t batch_size = DEFAULT_BATCH_SIZE) noexcept { return iterate_many(s.data(), s.size(), batch_size); }
    /* Same as stream_format::comma_delimited if allow_comma_separated is true */
    simdjson_result<document_stream> iterate_many(const char* buf, size_t len, size_t batch_size, bool allow_comma_separated) noexcept { return iterate_many(buf, len, batch_size, allow_comma_separated ? stream_format::comma_delimited : stream_format::whitespace_delimited); }
    simdjson_result<document_stream> iterate_many(const uint8_t* buf, size_t len, size_t batch_size, bool allow_comma_separated) noexcept { return iterate_many((const char*)buf, len, batch_size, allow_comma_separated); }
    simdjson_result<document_stream> iterate_many(padded_string_view s, size_t batch_size, bool allow_comma_separated) noexcept { return iterate_many(s.data(), s.size(), batch_size, allow_comma_separated); }
    simdjson_result<document_stream> iterate_many(const std::string& s, size_t batch_size, bool allow_comma_separated) noexcept { return iterate_many(s.data(), s.size(), batch_size, allow_comma_separated); }
    simdjson_result<document_stream> iterate_many(std::string& s, size_t batch_size, bool allow_comma_separated) noexcept { return iterate_many(s.data(), s.size(), batch_size, allow_comma_separated); }
    simdjson_result<document_stream> iterate_many(const padded_string& s, size_t batch_size, bool allow_comma_separated) noexcept { return iterate_many(s.data(), s.size(), batch_size, allow_comma_separated); }
    /* The content must be valid during the loop */
    simdjson_result<document_stream> iterate_many(const std::string&& s, size_t batch_size = DEFAULT_BATCH_SIZE) = delete;
    simdjson_result<document_stream> iterate_many(const padded_string&& s, size_t batch_size = DEFAULT_BATCH_SIZE) = delete;
    simdjson_result<document_stream> iterate_many(const std::string&& s, size_t batch_size, bool allow_comma_separated) = delete;
    simdjson_result<document_stream> iterate_many(const padded_string&& s, size_t batch_size, bool allow_comma_separated) = delete;
    simdjson_result<document_stream> iterate_many(const std::string&& s, size_t batch_size, stream_format format) = delete;
    simdjson_result<document_stream> iterate_many(const padded_string&& s, size_t batch_size, stream_format format) = delete;
    simdjson_result<document_stream> iterate_many(const char* buf, size_t batch_size = DEFAULT_BATCH_SIZE) noexcept = delete;

    /** Size of the biggest content read, and its limit */
    size_t capacity() const noexcept { return size; }
    size_t max_capacity() const noexcept { return max_size; }
    void set_max_capacity(size_t max_capacity) noexcept { max_size = max_capacity > 32 ? max_capacity : 32; }
    size_t max_depth() const noexcept { return depth; }
    /** Not needed: the memory is allocated when it is needed */
    simdjson_warn_unused error_code allocate(size_t capacity, size_t max_depth = DEFAULT_MAX_DEPTH) noexcept;
    /** For the next memory, which is the one having the strings. It must be valid up to the end of the parser, nullptr for the C library */
    void set_allocator(const buffer_allocator* allocator) noexcept { memory_allocator = allocator; }
    const buffer_allocator* get_allocator() const noexcept { return memory_allocator; }
    /** No effect, no thread is created */
    bool threaded;

    /** Decode a string in dst, which is then moved after it. The size of the string + 1 is always enough */
    simdjson_result<std::string_view> unescape(raw_json_string in, uint8_t*& dst, bool allow_replacement = false) const noexcept { return internal::to_result(internal::unescape(in.s, dst, allow_replacement)); }
    simdjson_result<std::string_view> unescape_wobbly(raw_json_string in, uint8_t*& dst) const noexcept { return internal::to_result(internal::unescape(in.s, dst, internal::state::wobbly)); }

    /** Parser of the current thread */
    static parser& get_parser();
    static bool release_parser();

private:
    friend class document_stream;
    error_code start(const char* buf, size_t len, size_t capacity) noexcept;
    std::unique_ptr<internal::state> it;
    size_t                           size;
    size_t                           max_size;
    size_t                           depth;
    const buffer_allocator*          memory_allocator;
};

inline simdjson_result<document> parser::iterate(const simdjson_result<padded_string>& json) noexcept {
    if (json.error()) {
        return json.error();
    }
    return iterate(padded_string_view(json.value_unsafe()));
}
inline simdjson_result<document> parser::iterate(const simdjson_result<padded_string_view>& json) noexcept {
    if (json.error()) {
        return json.error();
    }
    return iterate(json.value_unsafe());
}
}

/** -------------------------------------------------------------------------
        All the values
------------------------------------------------------------------------- **/

namespace internal {
/* Everything in a value is read and checked. Then the current place of the document is the same as before, or the start for the root value */
class walk {
public:
    enum event { object_start, object_end, array_start, array_end, key, string, int64, uint64, floating_point, boolean, null, finished };

    explicit walk(place v) noexcept;
    ~walk();
    walk(const walk&) = delete;
    walk& operator=(const walk&) = delete;
    error_code next(event& result) noexcept;

    const char*      raw;   /* Value in the content */
    text_view        text;  /* Name or string, in the content if there is no escape sequence */
    ondemand::number value;
    uint32_t         count; /* Values in the array or object which ends */

private:
    error_code read(const tfsjson_string& s) noexcept;
    state&         it;
    unsigned       first;   /* Level of the value */
    bool           is_before;
    tfsjson_parser p;       /* Current place of the document */
    tfsjson_string n;
    uint32_t       levels[1024];    /* Count of values * 2, + 1 for an object */
};
}

namespace ondemand {
template<typename Self, typename Base> template<typename Visitor> error_code value_functions<Self, Base>::visit(Visitor& visitor) {
    typedef internal::walk walk;
    internal::place v;
    SIMDJSON_TRY(open(v));
    SIMDJSON_TRY(v.it->error);
    for (walk x(v);;) {
        walk::event e;
        SIMDJSON_TRY(x.next(e));
        switch (e) {
            case walk::object_start:   SIMDJSON_TRY(visitor.on_object_start()); break;
            case walk::object_end:     SIMDJSON_TRY(visitor.on_object_end(x.count)); break;
            case walk::array_start:    SIMDJSON_TRY(visitor.on_array_start()); break;
            case walk::array_end:      SIMDJSON_TRY(visitor.on_array_end(x.count)); break;
            case walk::key:            SIMDJSON_TRY(visitor.on_key(std::string_view(x.text))); break;
            case walk::string:         SIMDJSON_TRY(visitor.on_string(std::string_view(x.text))); break;
            case walk::int64:          SIMDJSON_TRY(visitor.on_int64(x.value.get_int64(), x.raw)); break;
            case walk::uint64:         SIMDJSON_TRY(visitor.on_uint64(x.value.get_uint64(), x.raw)); break;
            case walk::floating_point: SIMDJSON_TRY(visitor.on_double(x.value.get_double(), x.raw)); break;
            case walk::boolean:        SIMDJSON_TRY(visitor.on_bool(*x.raw == 't')); break;
            case walk::null:           SIMDJSON_TRY(visitor.on_null()); break;
            case walk::finished:       return SUCCESS;
        }
    }
}
template<typename Visitor> error_code parser::visit(padded_string_view json, Visitor& visitor) {
    document doc;
    SIMDJSON_TRY(iterate(json).get(doc));
    return doc.visit(visitor);
}
}

/** -------------------------------------------------------------------------
        JSON text of a value
------------------------------------------------------------------------- **/

namespace internal {
/* Without exceptions, the text of the error is written */
inline std::ostream& write(std::ostream& out, simdjson_result<std::string_view>&& x) {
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
}

#define TFSJSON_SIMDJSON_TEXT(T) \
    inline simdjson_result<std::string_view> to_json_string(ondemand::T& x) noexcept { return internal::trimmed(x.raw_json()); } \
    inline simdjson_result<std::string_view> to_json_string(simdjson_result<ondemand::T> x) { return internal::trimmed(x.raw_json()); }
TFSJSON_SIMDJSON_TEXT(value)
TFSJSON_SIMDJSON_TEXT(array)
TFSJSON_SIMDJSON_TEXT(object)
TFSJSON_SIMDJSON_TEXT(document)
TFSJSON_SIMDJSON_TEXT(document_reference)
#undef TFSJSON_SIMDJSON_TEXT

namespace ondemand {
inline std::ostream& operator<<(std::ostream& out, value x) { return internal::write(out, x.raw_json()); }
inline std::ostream& operator<<(std::ostream& out, array x) { return internal::write(out, x.raw_json()); }
inline std::ostream& operator<<(std::ostream& out, object x) { return internal::write(out, x.raw_json()); }
inline std::ostream& operator<<(std::ostream& out, document& x) { return internal::write(out, x.raw_json()); }
inline std::ostream& operator<<(std::ostream& out, document_reference& x) { return internal::write(out, x.raw_json()); }
#if SIMDJSON_EXCEPTIONS
inline std::ostream& operator<<(std::ostream& out, simdjson_result<ondemand::value> x) { return internal::write(out, x.raw_json()); }
inline std::ostream& operator<<(std::ostream& out, simdjson_result<array> x) { return internal::write(out, x.raw_json()); }
inline std::ostream& operator<<(std::ostream& out, simdjson_result<object> x) { return internal::write(out, x.raw_json()); }
inline std::ostream& operator<<(std::ostream& out, simdjson_result<document>&& x) { return internal::write(out, x.raw_json()); }
inline std::ostream& operator<<(std::ostream& out, simdjson_result<document_reference>&& x) { return internal::write(out, x.raw_json()); }
#endif
}

#if SIMDJSON_SUPPORTS_CONCEPTS
/** -------------------------------------------------------------------------
        C++20: types of the standard library, and similar types
------------------------------------------------------------------------- **/

namespace internal {
template<typename T> concept is_readable = (std::is_arithmetic_v<T> && !std::is_same_v<T, bool>) || std::floating_point<T> || concepts::constructible_from_string_view<T>
#if SIMDJSON_SUPPORTS_CHAR8_T
    || concepts::constructible_from_u8string_view<T>
#endif
    || concepts::appendable_containers<T> || concepts::string_view_keyed_map<T> || concepts::smart_pointer<T> || concepts::optional_type<T>;

/* Big elements and strings are read directly in the container, others are faster with a copy */
template<typename T> concept is_read_in_place = requires(T& x) { { x.emplace_back() } -> std::same_as<typename T::value_type&>; x.pop_back(); }
    && !std::is_trivially_copyable_v<typename T::value_type> && (sizeof(typename T::value_type) > 32 || concepts::constructible_from_string_view<typename T::value_type>);

/* Call of a function if it is not cancelled: nothing stays after an error or an exception */
template<typename Func> struct rollback {
    Func func;
    bool is_active = true;
    ~rollback() { if (is_active) { func(); } }
};
template<typename Func> rollback(Func) -> rollback<Func>;

/* Others need memory or call functions of the user */
template<typename T, typename V> struct is_nothrow_readable : std::is_arithmetic<T> {};
template<concepts::optional_type T, typename V> struct is_nothrow_readable<T, V> { enum { value = nothrow_deserializable<typename T::value_type, V> }; };

template<typename Number, typename T> error_code convert(simdjson_result<Number>&& x, T& out) noexcept {
    Number n;
    SIMDJSON_TRY(std::move(x).get(n));
    if constexpr (std::is_integral_v<T>) {
        if (n > std::numeric_limits<T>::max() || n < std::numeric_limits<T>::min()) {
            return NUMBER_OUT_OF_RANGE;
        }
    }
    out = static_cast<T>(n);
    return SUCCESS;
}
}

/** Value with one of these types:
 *  - number or character (string with only 1 character),
 *  - string, and all classes which can be created from a string view,
 *  - container of values: the elements of the array are added to the ones which are already in the container,
 *  - map of values with strings as keys: the previous content of the map is removed,
 *  - optional or smart pointer: empty if the value is null.
 *  After an error, what was read before is kept in the containers. Other types need their own tag_invoke() */
template<internal::is_readable T, typename V> error_code tag_invoke(deserialize_tag, V& v, T& out) noexcept(internal::is_nothrow_readable<T, V>::value) {
    if constexpr (std::is_same_v<T, char>) {
        std::string_view x;
        SIMDJSON_TRY(v.get_string().get(x));
        if (x.size() != 1) {
            return INCORRECT_TYPE;
        }
        out = x[0];
        return SUCCESS;
    }
    else if constexpr (std::unsigned_integral<T>) {
        return internal::convert(v.get_uint64(), out);
    }
    else if constexpr (std::signed_integral<T>) {
        return internal::convert(v.get_int64(), out);
    }
    else if constexpr (std::is_same_v<T, float>) {
        return v.get_float().get(out);
    }
    else if constexpr (std::floating_point<T>) {
        return internal::convert(v.get_double(), out);
    }
    else if constexpr (concepts::constructible_from_string_view<T>) {
        std::string_view x;
        SIMDJSON_TRY(v.get_string().get(x));
        internal::assign(out, x, 0);
        return SUCCESS;
    }
#if SIMDJSON_SUPPORTS_CHAR8_T
    else if constexpr (concepts::constructible_from_u8string_view<T>) {
        std::u8string_view x;
        SIMDJSON_TRY(v.get_u8string().get(x));
        internal::assign(out, x, 0);
        return SUCCESS;
    }
#endif
    else if constexpr (concepts::appendable_containers<T>) {
        typedef typename T::value_type element;
        static_assert(deserializable<element>, "The type of the elements of the container is not supported.");
        static_assert(std::is_default_constructible_v<element>, "The type of the elements of the container must be default constructible.");
        ondemand::array elements;
        if constexpr (std::is_same_v<V, ondemand::array>) {
            elements = v;
        }
        else {
            SIMDJSON_TRY(v.get_array().get(elements));
        }
        for (auto x : elements) {
            if constexpr (requires(element e) { out.try_emplace_back(std::move(e)); out.size() >= out.max_size(); }) { /* Its capacity is fixed */
                if (out.size() >= out.max_size()) {
                    return CAPACITY;
                }
            }
            if constexpr (internal::is_read_in_place<T>) {
                element& e = out.emplace_back();
                internal::rollback cancel{[&] { out.pop_back(); }};
                SIMDJSON_TRY(x.template get<element>(e));
                cancel.is_active = false;
            }
            else {
                element e;
                SIMDJSON_TRY(x.template get<element>(e));
                internal::add(internal::priority<6>(), out, std::move(e));
            }
        }
        return SUCCESS;
    }
    else if constexpr (concepts::string_view_keyed_map<T>) {
        typedef typename T::mapped_type element;
        static_assert(deserializable<element>, "The type of the values of the map is not supported.");
        static_assert(std::is_default_constructible_v<element>, "The type of the values of the map must be default constructible.");
        ondemand::object fields;
        if constexpr (std::is_same_v<V, ondemand::object>) {
            fields = v;
        }
        else {
            SIMDJSON_TRY(v.get_object().get(fields));
        }
        out.clear();
        for (auto x : fields) {
            std::string_view key;
            element e;
            SIMDJSON_TRY(x.unescaped_key().get(key));
            SIMDJSON_TRY(x.value().template get<element>(e));
            out.emplace(typename T::key_type(key), std::move(e));
        }
        return SUCCESS;
    }
    else {
        bool is_null;
        SIMDJSON_TRY(v.is_null().get(is_null));
        if (is_null) {
            out.reset();
            return SUCCESS;
        }
        /* After an error, the previous content is not modified */
        if constexpr (concepts::smart_pointer<T>) {
            typedef typename T::element_type element;
            static_assert(deserializable<element, V>, "The type in the smart pointer is not supported.");
            static_assert(std::is_default_constructible_v<element>, "The type in the smart pointer must be default constructible.");
            std::unique_ptr<element> e(new (std::nothrow) element());
            if (!e) {
                return MEMALLOC;
            }
            SIMDJSON_TRY(v.template get<element>(*e));
            out = std::move(e);
        }
        else {
            typedef typename T::value_type element;
            static_assert(deserializable<element, V>, "The type in the optional type is not supported.");
            static_assert(std::is_default_constructible_v<element>, "The type in the optional type must be default constructible.");
            if (out) {
                element e;
                SIMDJSON_TRY(v.template get<element>(e));
                out.emplace(std::move(e));
            }
            else {
                out.emplace();
                internal::rollback cancel{[&] { out.reset(); }};
                SIMDJSON_TRY(v.template get<element>(*out));
                cancel.is_active = false;
            }
        }
        return SUCCESS;
    }
}
#endif

#if SIMDJSON_SUPPORTS_CONCEPTS
/** -------------------------------------------------------------------------
        C++20: document in a single expression
------------------------------------------------------------------------- **/

namespace internal {
/* These types are a place in the document, so they can not be used if the document is temporary */
template<typename T> concept is_place = std::is_same_v<T, ondemand::array> || std::is_same_v<T, ondemand::object> || std::is_same_v<T, ondemand::value> || std::is_same_v<T, ondemand::document_reference>;

/* Result of from(): document which is converted to the type requested by the caller */
class from_result {
public:
    from_result(ondemand::parser& owner_, padded_string_view json) noexcept : owner(&owner_) { status = owner->iterate(json).get(doc); }
    from_result(const from_result&) = delete;
    from_result& operator=(const from_result&) = delete;

    ondemand::parser& parser() noexcept { return *owner; }
    template<typename T> simdjson_warn_unused simdjson_result<T> result() & TFSJSON_SIMDJSON_NOEXCEPT(T, ondemand::document) {
        if (status) {
            return status;
        }
        return doc.get<T>();
    }
    template<typename T> simdjson_warn_unused error_code get(T& out) & TFSJSON_SIMDJSON_NOEXCEPT(T, ondemand::document) { return status ? status : doc.get<T>(out); }
    template<typename T> simdjson_warn_unused std::optional<T> optional() & TFSJSON_SIMDJSON_NOEXCEPT(T, ondemand::document) {
        std::optional<T> out(std::in_place);
        if (get<T>(*out)) {
            out.reset();
        }
        return out;
    }
    template<typename T> requires(!is_place<T>) simdjson_warn_unused simdjson_result<T> result() && TFSJSON_SIMDJSON_NOEXCEPT(T, ondemand::document) { return result<T>(); }
    template<typename T> requires(!is_place<T>) simdjson_warn_unused error_code get(T& out) && TFSJSON_SIMDJSON_NOEXCEPT(T, ondemand::document) { return get<T>(out); }
    template<typename T> requires(!is_place<T>) simdjson_warn_unused std::optional<T> optional() && TFSJSON_SIMDJSON_NOEXCEPT(T, ondemand::document) { return optional<T>(); }
    simdjson_warn_unused simdjson_result<ondemand::array> array() & noexcept { return result<ondemand::array>(); }
    simdjson_warn_unused simdjson_result<ondemand::object> object() & noexcept { return result<ondemand::object>(); }
    simdjson_warn_unused simdjson_result<ondemand::number> number() noexcept { return result<ondemand::number>(); }
#if SIMDJSON_EXCEPTIONS
    template<typename T> operator T() & noexcept(false) { return result<T>().take_value(); }
    template<typename T> requires(!is_place<T>) operator T() && noexcept(false) { return result<T>().take_value(); }
#endif

private:
    ondemand::parser*  owner;
    ondemand::document doc;
    error_code         status;
};

struct from_function {
    from_result operator()(padded_string_view json) const noexcept { return from_result(ondemand::parser::get_parser(), json); }
    from_result operator()(ondemand::parser& parser, padded_string_view json) const noexcept { return from_result(parser, json); }
};
}

/** Value of a document in a single expression: "Car car = simdjson::from(json);", or "simdjson::from(json).get(car)" without exceptions.
 *  A parser can be provided before the content, else it is the one of the thread, see parser::get_parser() */
inline constexpr internal::from_function from{};
#endif

#if SIMDJSON_SUPPORTS_RANGES
/** -------------------------------------------------------------------------
        C++20: ranges
------------------------------------------------------------------------- **/

namespace ondemand {

/** array_iterator or object_iterator with the functions needed by std::input_iterator */
template<typename Iterator> class range_iterator {
public:
    typedef std::input_iterator_tag iterator_concept;
    typedef typename Iterator::value_type value_type;
    typedef typename Iterator::difference_type difference_type;

    simdjson_inline range_iterator() noexcept {}
    explicit simdjson_inline range_iterator(const Iterator& it_) noexcept : it(it_) {}
    simdjson_inline value_type operator*() const noexcept { Iterator x = it; return *x; }
    simdjson_inline range_iterator& operator++() noexcept { ++it; return *this; }
    simdjson_inline void operator++(int) noexcept { ++it; }
    simdjson_inline bool operator==(const range_iterator& other) const noexcept { return it == other.it; }

private:
    Iterator it;
};
typedef range_iterator<array_iterator> array_range_iterator;
typedef range_iterator<object_iterator> object_range_iterator;

/** Elements of an array or fields of an object as a std::ranges::view. It is empty if there is an error at the start, see error() */
template<typename Iterator> class range : public std::ranges::view_base {
public:
    simdjson_inline range() noexcept : status(SUCCESS) {}
    explicit simdjson_inline range(simdjson_result<Iterator>&& x) noexcept { status = std::move(x).get(first); }
    simdjson_inline range_iterator<Iterator> begin() noexcept { return range_iterator<Iterator>(first); }
    simdjson_inline range_iterator<Iterator> end() noexcept { return range_iterator<Iterator>(); }
    simdjson_inline error_code error() const noexcept { return status; }

private:
    Iterator   first;
    error_code status;
};
typedef range<array_iterator> array_range;
typedef range<object_iterator> object_range;

simdjson_inline array_range get_range(array& x) noexcept { return array_range(x.begin()); }
simdjson_inline object_range get_key_value_range(object& x) noexcept { return object_range(x.begin()); }
#if SIMDJSON_EXCEPTIONS
simdjson_inline array_range get_range(simdjson_result<array> x) { return get_range(x.value()); }
simdjson_inline object_range get_key_value_range(simdjson_result<object> x) { return get_key_value_range(x.value()); }
#endif
}
#endif

/** -------------------------------------------------------------------------
        Implementation: there is only one
------------------------------------------------------------------------- **/

class implementation {
public:
    std::string name() const { return "tfsjson"; }
    std::string description() const { return "Compatibility layer based on tfsjson"; }
    bool supported_by_runtime_system() const { return true; }

    simdjson_warn_unused error_code minify(const uint8_t* buf, size_t len, uint8_t* dst, size_t& dst_len) const noexcept { return TFSJSON_SIMDJSON_NAMESPACE::minify((const char*)buf, len, (char*)dst, dst_len); }
    simdjson_warn_unused error_code strip_comments(const uint8_t* src, uint8_t* dst, size_t len) const noexcept { return TFSJSON_SIMDJSON_NAMESPACE::strip_comments((const char*)src, (char*)dst, len); }
    simdjson_warn_unused bool validate_utf8(const char* buf, size_t len) const noexcept { return TFSJSON_SIMDJSON_NAMESPACE::validate_utf8(buf, len); }
};

/** The one in use. Another value can be set, without effect */
inline const implementation*& get_active_implementation() noexcept {
    static const implementation only;
    static const implementation* active = &only;
    return active;
}
inline const implementation* builtin_implementation() noexcept { return get_active_implementation(); }

namespace internal {
struct available_implementation_list {
    const implementation* const* begin() const noexcept { return &get_active_implementation(); }
    const implementation* const* end() const noexcept { return begin() + 1; }
    size_t size() const noexcept { return 1; }
    const implementation* detect_best_supported() const noexcept { return *begin(); }
    const implementation* operator[](std::string_view name) const noexcept { return name == (*begin())->name() ? *begin() : nullptr; }
};
}
inline internal::available_implementation_list get_available_implementations() noexcept { return internal::available_implementation_list(); }

namespace builtin { using namespace TFSJSON_SIMDJSON_NAMESPACE; }
}

/* Not in a namespace, as with simdjson */
#ifndef TFSJSON_SIMDJSON_DEFAULT_NAMESPACE
namespace TFSJSON_SIMDJSON_NAMESPACE {
#endif
inline TFSJSON_SIMDJSON_NAMESPACE::padded_string operator""_padded(const char* s, size_t len) { return TFSJSON_SIMDJSON_NAMESPACE::padded_string(s, len); }
#if SIMDJSON_SUPPORTS_CHAR8_T
inline TFSJSON_SIMDJSON_NAMESPACE::padded_string operator""_padded(const char8_t* s, size_t len) { return TFSJSON_SIMDJSON_NAMESPACE::padded_string(s, len); }
#endif
#ifndef TFSJSON_SIMDJSON_DEFAULT_NAMESPACE
}
#endif

#endif /* TFSJSON_SIMDJSON_H */

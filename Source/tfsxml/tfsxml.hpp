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
 * C++11 layer over tfsxml.h (header only, no allocation except in str(), and in view() for a content to decode)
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

#ifndef TFSXML_HPP
#define TFSXML_HPP

#include "tfsxml.h"
#include <cstddef>
#include <cstring>
#include <iterator>
#include <limits>
#include <string>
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

/** Part of the content, not decoded, it can be provided to the functions of tfsxml.h */
class string : public tfsxml_string {
public:
    string() : tfsxml_string() {}
    string(const tfsxml_string& s) : tfsxml_string(s) {}

    /** true if there is a content, even if it is empty */
    explicit operator bool() const { return buf != nullptr; }

    /** Comparison of the decoded content */
    bool operator==(const char* s) const { return is_encoded() ? tfsxml_equal(*this, s) != 0 : is_same(s, std::strlen(s)); }
    bool operator!=(const char* s) const { return !(*this == s); }
    bool operator==(const std::string& s) const { return is_encoded() ? str() == s : is_same(s.data(), s.size()); }
    bool operator!=(const std::string& s) const { return !(*this == s); }
    bool operator==(const string_view& s) const { return is_encoded() ? string_view(str()) == s : is_same(s.data(), s.size()); }
    bool operator!=(const string_view& s) const { return !(*this == s); }

    /** true if the content is not the same after decoding (escaped characters...) */
    bool is_encoded() const { return (flags & TFSXML_ENCODED) != 0; }

    /** Decoded content, without copy if there is nothing to decode (most of cases), else decoded in the provided string
     *
     * The result can be used as long as the content is kept and the provided string is not modified, it is not NUL terminated.
     * The same string can be provided for all the calls, so it is allocated only once.
     * Another type can be requested, if it can be constructed from a pointer and a size: view<other_view>(s)
     */
    template<typename View = string_view>
    View view(std::string& decoded) const {
        if (!is_encoded()) {
            return View(buf, len);
        }
        decoded.resize(static_cast<std::size_t>(len) + 1);
        decoded.resize(tfsxml_decode_buffer(&decoded[0], len + 1, this));
        return View(decoded.data(), decoded.size());
    }
    template<typename View = string_view>
    View view(const std::string&&) const = delete; /* The decoded content would not be kept */

    /** Decoded content, as a copy */
    std::string str() const { return buf ? tfsxml_decode(*this) : std::string(); }

    /** Content as is, without decoding */
    template<typename View = string_view>
    View raw() const { return View(buf, len); }

    /** Convert to an integer, a floating point number or a boolean
     *
     * @return  false if the content can not be converted to this type (value is then not modified)
     */
    template<typename T>
    bool to(T& value) const { return convert(value, kind<T>()); }

    /** Same, with the value to return if the content can not be converted */
    template<typename T>
    T get(T default_value = T()) const { to(default_value); return default_value; }

private:
    bool is_same(const char* s, std::size_t size) const { return buf && len == size && (!size || !std::memcmp(buf, s, size)); }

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
        int64_t result;
        if (tfsxml_to_int64(this, &result) || result < (std::numeric_limits<T>::min)() || result > (std::numeric_limits<T>::max)()) {
            return false;
        }
        value = static_cast<T>(result);
        return true;
    }
    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_unsigned>) const {
        uint64_t result;
        if (tfsxml_to_uint64(this, &result) || result > (std::numeric_limits<T>::max)()) {
            return false;
        }
        value = static_cast<T>(result);
        return true;
    }
    template<typename T>
    bool convert(T& value, std::integral_constant<int, is_float>) const {
        double result;
        if (tfsxml_to_double(this, &result) || result > (std::numeric_limits<T>::max)() || result < -(std::numeric_limits<T>::max)()) {
            return false;
        }
        value = static_cast<T>(result);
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
    attribute_iterator begin() const { return doc ? attribute_iterator(doc, id) : attribute_iterator(); }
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
    tfsxml_type_t type() const { return tfsxml_type(&n); }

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

    iterator begin() { return init_result ? iterator() : iterator(this, 0); }
    iterator end() { return iterator(); }

    /** Access to the parser, for using the functions of tfsxml.h */
    tfsxml_parser* parser() { return &p; }

private:
    friend class element;
    friend class iterator;
    friend class attribute_iterator;

    void init(const void* data, std::size_t size) {
        depth = 0;
        id = 0;
        init_result = size > (std::numeric_limits<unsigned>::max)() ? TFSXML_END : tfsxml_init(&p, data, static_cast<unsigned>(size), 0);
        if (!init_result) {
            tfsxml_finish(&p);
        }
    }

    /* Next element at a level, the deeper ones are left */
    bool next(unsigned level, string& n) {
        id++;
        for (; depth > level; depth--) {
            if (tfsxml_leave(&p)) {
                return false;
            }
        }
        if (depth < level) {
            return false;
        }
        const int result = tfsxml_next(&p, &n);
        if (result == TFSXML_END) {
            if (depth) {
                depth--;
            }
        }
        return !result;
    }

    tfsxml_parser p;
    unsigned      depth; /* Count of entered elements */
    unsigned      id;    /* Current element */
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
    return iterator(doc, ++doc->depth);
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

inline attribute_iterator& attribute_iterator::operator++() {
    if (doc->id != id || tfsxml_attr(&doc->p, &a.name, &a.value)) {
        doc = nullptr;
    }
    return *this;
}

} /* namespace */

#endif

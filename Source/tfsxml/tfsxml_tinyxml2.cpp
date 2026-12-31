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
 * Compatibility layer with the tinyxml2 API, based on tfsxml
 *
 * The behavior of tinyxml2 6.2.0 is reproduced, including its quirks (see
 * Source/Doc/TinyXml2.md).
 */

#include "tfsxml_tinyxml2.h"
#include "tfsxml.h"
#include <cstdarg>
#include <new>
#include <set>

#if defined(_MSC_VER)
    #define TFSXML_SSCANF sscanf_s
#else
    #define TFSXML_SSCANF sscanf
#endif

/* Rare cases are not in the functions using them, frequent ones are always there */
#if defined(_MSC_VER)
    #define TFSXML_NOINLINE __declspec(noinline)
    #define TFSXML_FORCEINLINE __forceinline
#elif defined(__GNUC__)
    #define TFSXML_NOINLINE __attribute__((noinline))
    #define TFSXML_FORCEINLINE inline __attribute__((always_inline))
#else
    #define TFSXML_NOINLINE
    #define TFSXML_FORCEINLINE inline
#endif

namespace TFSXML_TINYXML2_NAMESPACE
{

/* Flags of nodes and attributes, in addition to TFSXML_RAW (value not yet decoded): decoding to do */
enum {
    TFSXML_ENTITIES = 0x02,     /* Entities and character references */
    TFSXML_COLLAPSE = 0x04,     /* Whitespaces are collapsed (COLLAPSE_WHITESPACE) */
    TFSXML_CR       = 0x08      /* Line endings (CR LF, LF CR and CR become LF), there is a CR in the document */
};

/* Characters, as seen by tinyxml2 */
enum {
    TFSXML_NAME       = 1,      /* In a name */
    TFSXML_NAME_START = 2,      /* At the start of a name */
    TFSXML_WHITESPACE = 4
};
static const unsigned char tfsxml_characters[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 4, 4, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 0, 0, 0, 0, 0,
    0, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0, 0, 0, 0, 3,
    0, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0, 0, 0, 0, 0,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
};
#define TFSXML_IS(c, type) (tfsxml_characters[(unsigned char)(c)] & (type))

/* First c1 or c2 in [p, end), end if there is none */
static const char* tfsxml_find(const char* p, const char* end, char c1, char c2)
{
#if defined(__wasm__)
    /* By words of 8 bytes, because memchr() is slow */
    const unsigned long long ones = ~0ULL / 255;
    for (; end - p >= 8; p += 8) {
        unsigned long long x;
        memcpy(&x, p, 8);
        const unsigned long long y = x ^ (ones * (unsigned char)c2);
        x ^= ones * (unsigned char)c1;
        if ((((x - ones) & ~x) | ((y - ones) & ~y)) & (ones << 7)) {
            break;
        }
    }
    while (p < end && *p != c1 && *p != c2) {
        p++;
    }
    return p;
#else
    const char* q = (const char*)memchr(p, c1, (size_t)(end - p));
    if (q) {
        end = q;
    }
    q = c1 == c2 ? 0 : (const char*)memchr(p, c2, (size_t)(end - p));
    return q ? q : end;
#endif
}

/* The parsed content is ended by 8 NUL, so its end is not checked by the following functions */

/* First pattern ("?>", "-->" or "]]>") in [p, end), NULL if there is none. Without strstr(), because AddressSanitizer reads all the content at each call */
static char* tfsxml_search(char* p, const char* end, const char* pattern)
{
    const size_t len = strlen(pattern);
    for (; (p = (char*)memchr(p, *pattern, (size_t)(end - p))) != 0; p++) {
        if (!memcmp(p, pattern, len)) {
            return p;
        }
    }
    return 0;
}

/* End of a name */
static char* tfsxml_name_end(char* p)
{
    while (TFSXML_IS(*p, TFSXML_NAME)) {
        p++;
    }
    return p;
}

/* Without memcmp(), because GCC does not replace it by a comparison in a loop */
static inline bool tfsxml_is_same_4(const char* a, const char* b)
{
    unsigned x;
    unsigned y;
    memcpy(&x, a, 4);
    memcpy(&y, b, 4);
    return x == y;
}

/* Same names. Only their bytes are read, because the processor waits if it reads bytes just written (NUL after a name) with older ones */
static inline bool tfsxml_is_same(const char* a, const char* b, size_t len)
{
    if (len < 4) {
        while (len && a[len - 1] == b[len - 1]) {
            len--;
        }
        return !len;
    }
    for (len -= 4; len >= 4 && tfsxml_is_same_4(a, b); len -= 4) {
        a += 4;
        b += 4;
    }
    return tfsxml_is_same_4(a, b) && tfsxml_is_same_4(a + len, b + len);
}

/* First character which is not a whitespace */
static char* tfsxml_skip_whitespaces(char* p)
{
    while (TFSXML_IS(*p, TFSXML_WHITESPACE)) {
        p++;
        while (!memcmp(p, "    ", 4)) {
            p += 4;
        }
    }
    return p;
}

/* Character reference starting at p ("&#") in [p, end)
 * return the position after the reference, NULL if it is invalid
 * Same decisions as tinyxml2: digits are read backward from the first ";" up to "x" or "#",
 * a value is computed even with overflows, "&#" just before the end is removed
 * cache is for references of the same content in increasing order: the next ";" is not searched again and
 * the digits before it are not read again */
struct tfsxml_reference_cache {
    const char* semicolon;      /* First ";" after the last reference, end if there is none, NULL if not yet searched */
    bool        isInvalid[2];   /* Digits before semicolon are invalid (decimal, hexadecimal) */
};

static const char* tfsxml_character_reference(const char* p, const char* end, char* utf8, int* length, tfsxml_reference_cache& cache)
{
    unsigned long ucs = 0;
    unsigned mult = 1;
    const char* semicolon;
    const char* q;

    *length = 0;
    if (end - p <= 2) {
        return p + 1;
    }
    const bool isHexa = p[2] == 'x';
    if (!cache.semicolon || cache.semicolon < p + 2) {
        cache.semicolon = (const char*)memchr(p + 2, ';', (size_t)(end - (p + 2)));
        if (!cache.semicolon) {
            cache.semicolon = end;
        }
        cache.isInvalid[0] = cache.isInvalid[1] = false;
    }
    semicolon = cache.semicolon;
    if (semicolon == end || cache.isInvalid[isHexa]) {
        return 0;
    }
    if (isHexa) {
        for (q = semicolon - 1; *q != 'x'; q--) {
            unsigned digit;
            if (*q >= '0' && *q <= '9') {
                digit = (unsigned)(*q - '0');
            }
            else if (*q >= 'a' && *q <= 'f') {
                digit = (unsigned)(*q - 'a' + 10);
            }
            else if (*q >= 'A' && *q <= 'F') {
                digit = (unsigned)(*q - 'A' + 10);
            }
            else {
                cache.isInvalid[isHexa] = true;
                return 0;
            }
            ucs += mult * digit;
            mult *= 16;
        }
    }
    else {
        for (q = semicolon - 1; *q != '#'; q--) {
            if (*q < '0' || *q > '9') {
                cache.isInvalid[isHexa] = true;
                return 0;
            }
            ucs += mult * (unsigned)(*q - '0');
            mult *= 10;
        }
    }
    XMLUtil::ConvertUTF32ToUTF8(ucs, utf8, length);
    return semicolon + 1;
}

/* Predefined entity starting at p ("&") in a value ended by NUL, return the position after it, NULL if it is unknown */
static const char* tfsxml_entity(const char* p, char* value)
{
    if (!memcmp(p, "&lt;", 4)) {
        *value = '<';
        return p + 4;
    }
    if (!memcmp(p, "&gt;", 4)) {
        *value = '>';
        return p + 4;
    }
    if (!memcmp(p, "&amp", 4) && p[4] == ';') {
        *value = '&';
        return p + 5;
    }
    if (!memcmp(p, "&quo", 4) && p[4] == 't' && p[5] == ';') {
        *value = '"';
        return p + 6;
    }
    if (!memcmp(p, "&apo", 4) && p[4] == 's' && p[5] == ';') {
        *value = '\'';
        return p + 6;
    }
    return 0;
}

/* Whitespace collapsing of a string ended by NUL (COLLAPSE_WHITESPACE) */
static char* tfsxml_collapse(char* s)
{
    while (XMLUtil::IsWhiteSpace(*s)) {
        s++;
    }
    if (*s) {
        const char* p = s;
        char* q = s;
        while (*p) {
            if (XMLUtil::IsWhiteSpace(*p)) {
                while (XMLUtil::IsWhiteSpace(*p)) {
                    p++;
                }
                if (!*p) {
                    break;
                }
                *q++ = ' ';
            }
            *q++ = *p++;
        }
        *q = '\0';
    }
    return s;
}

/* Line numbers of increasing positions */
class TfsxmlLines
{
public:
    /* ended: LF replaced by the end of a name, in the order of the content */
    TfsxmlLines(const char* begin, const std::vector<const char*>& ended_) : p(begin), line(1), ended(ended_), next(0) {}

    int At(const char* pos)
    {
        while (p < pos && (p = (const char*)memchr(p, '\n', (size_t)(pos - p))) != 0) {
            p++;
            line++;
        }
        p = pos;
        for (; next < ended.size() && ended[next] < pos; next++) {
            line++;
        }
        return line;
    }

private:
    const char*                     p;
    int                             line;
    const std::vector<const char*>& ended;
    size_t                          next;
};

/* Threads reading different nodes may use the memory or the line numbers of the document at the same time
 * This is rare and short, so there is no need of std::mutex, which depends on a thread library */
struct TfsxmlLock {
    explicit TfsxmlLock(std::atomic<bool>& locked_) : locked(locked_)
    {
        while (locked.exchange(true, std::memory_order_acquire)) {
        }
    }
    ~TfsxmlLock() { locked.store(false, std::memory_order_release); }

    std::atomic<bool>& locked;
};

/** -------------------------------------------------------------------------
        Parser
------------------------------------------------------------------------- **/

/*
 * tfsxml provides the text, the markup and the attributes, which are checked
 * with the tinyxml2 grammar. The most frequent tags (start tag without
 * attributes, end tag of the current element) are read directly. When tfsxml
 * and tinyxml2 would not agree on a tag (e.g. whitespace after "<"), the tag
 * is parsed here. The end of the content is also parsed here, for having the
 * same errors as tinyxml2.
 * Functions return the position after what they parse, NULL if the parsing is
 * finished.
 */
class TfsxmlParser
{
public:
    TfsxmlParser(XMLDocument* document, char* begin, char* end, bool hasCR);
    void Run();
    XMLNode* LastTop() const;

private:
    void SetPosition(char* p);
    bool HasMore();
    char* Tail(char* p);
    char* Markup();
    char* StartTag(char* lt, char* nameEnd);
    char* ParseTag(char* lt);
    char* ParseAttributes(char* lt, char* name, char* nameEnd, char* p, XMLElement::ElementClosingType closingType);
    char* AddElement(char* lt, char* name, char* nameEnd, char* p, XMLElement::ElementClosingType closingType);
    void EndElement();
    void EndName(char* nameEnd);
    void AddLine(const char* lf);
    void ResetAttributes();
    bool AddAttribute(char* name, char* nameEnd, char* value, char* valueEnd, unsigned flags);
    bool IsUsed(const char* name, size_t len);
    void AddTexts(char* start, char* pos, char* e);
    void AddText(char* start, char* pos, char* e, unsigned flags, bool isCData);
    bool AddDeclaration(char* lt, char* e);
    template<class T>
    void Add(char* start, char* pos, char* e);
    void Link(XMLNode* node);
    void Error(XMLError error, const char* pos, const char* format = 0, const char* arg = 0);

    XMLDocument*        doc;
    char*               begin;
    char*               end;
    tfsxml_parser       priv;
    tfsxml_string       s;                  /* Text, markup or attribute name */
    tfsxml_string       v;                  /* Attribute value */
    XMLNode*            parent;             /* Parent of new nodes */
    XMLNode*            last;               /* Last child of parent */
    XMLNode**           next;               /* Link to the next node */
    int                 depth;              /* Nesting level as counted by tinyxml2 (1 for the document content) */
    unsigned            rawFlags;           /* Decoding of all contents */
    unsigned            textFlags;          /* Decoding of all texts */
    unsigned            entityFlags;        /* Decoding of texts and attributes with entities */

    /* Attributes of the current tag */
    XMLAttribute*       firstAttr;
    XMLAttribute**      nextAttr;           /* Link to the next one */
    unsigned long long  attrHashes;         /* One bit per hash of the names */
    size_t              attrCount;
    XMLAttribute**      nextAttrName;       /* Link to the first one not in attrNames, NULL if attrNames is not used */
    std::set<std::string> attrNames;        /* Names, only if there are a lot of them */
};

TfsxmlParser::TfsxmlParser(XMLDocument* document, char* begin_, char* end_, bool hasCR) :
    doc(document),
    begin(begin_),
    end(end_),
    priv(),
    s(),
    v(),
    parent(document),
    last(0),
    next(&document->_firstChild),
    depth(1),
    rawFlags(hasCR ? (unsigned)XMLNode::TFSXML_RAW | TFSXML_CR : 0),
    textFlags(rawFlags | (document->_whitespaceMode == COLLAPSE_WHITESPACE ? (unsigned)XMLNode::TFSXML_RAW | TFSXML_COLLAPSE : 0)),
    entityFlags(document->_processEntities ? (unsigned)XMLNode::TFSXML_RAW | TFSXML_ENTITIES : 0)
{
}

/* Position of tfsxml: between 2 items, nothing is skipped */
void TfsxmlParser::SetPosition(char* p)
{
    const size_t left = (size_t)(end - p);
    priv.buf = p;
    priv.len = left > UINT_MAX ? UINT_MAX : (unsigned)left;
    priv.flags = 0;
}

/* More data is needed by tfsxml: the window of data is extended if the content is bigger than what tfsxml supports at once */
bool TfsxmlParser::HasMore()
{
    const size_t left = (size_t)(end - priv.buf);
    if (left <= priv.len || priv.len == UINT_MAX) {
        return false;
    }
    priv.len = left > UINT_MAX ? UINT_MAX : (unsigned)left;
    return true;
}

/* The end of a text which is not a CDATA section is ended by NUL later, because it is the "<" of the next markup */
TFSXML_FORCEINLINE void TfsxmlParser::AddText(char* start, char* pos, char* e, unsigned flags, bool isCData)
{
    if (isCData) {
        *e = '\0';
    }
    Link(new (doc->Alloc(sizeof(XMLText))) XMLText(parent, last, start, (size_t)(e - start), pos, flags, isCData));
}

/* p is after the start tag */
TFSXML_FORCEINLINE char* TfsxmlParser::AddElement(char* lt, char* name, char* nameEnd, char* p, XMLElement::ElementClosingType closingType)
{
    *nameEnd = '\0';
    XMLElement* const element = new (doc->Alloc(sizeof(XMLElement))) XMLElement(parent, last, name, (size_t)(nameEnd - name), lt, closingType, firstAttr);
    Link(element);
    if (closingType == XMLElement::OPEN) {
        parent = element;
        last = 0;
        next = &element->_firstChild;
        if (p == end) {
            Error(XML_ERROR_MISMATCHED_ELEMENT, lt, "XMLElement name=%s", name);
            return 0;
        }
        if (++depth == TINYXML2_MAX_ELEMENT_DEPTH) {
            Error(XML_ELEMENT_DEPTH_EXCEEDED, p, "Element nesting is too deep.");
            return 0;
        }
    }
    return p;
}

void TfsxmlParser::Run()
{
    char* p = tfsxml_skip_whitespaces(begin);
    doc->_writeBOM = !strncmp(p, "\xEF\xBB\xBF", 3);
    if (doc->_writeBOM) {
        p += 3;
    }
    if (p == end) {
        doc->SetError(XML_ERROR_EMPTY_DOCUMENT, 0, 0);
        return;
    }

    while (p) {
        char* const start = p;
        char* nameEnd = 0; /* Of a start tag */
        int result;
        p = tfsxml_skip_whitespaces(p); /* Not a node if there is only that */

        /* Most frequent tags */
        if (*p == '<' && p[1] == '/') {
            const size_t len = parent->_valueLen; /* 0 for the document, UINT_MAX if the length is not known */
            if (len - 1 < UINT_MAX - 1 && tfsxml_is_same(p + 2, parent->_value, len) && p[2 + len] == '>') {
                *p = '\0'; /* End of the previous text */
                p += len + 3;
                EndElement();
                continue;
            }
        }
        else if (*p == '<' && TFSXML_IS(p[1], TFSXML_NAME_START)) {
            nameEnd = tfsxml_name_end(p + 1);
            if (*nameEnd == '>') {
                *p = '\0';
                firstAttr = 0;
                p = AddElement(p, p + 1, nameEnd, nameEnd + 1, XMLElement::OPEN);
                continue;
            }
        }

        SetPosition(p);
        if (*p != '<' || p[1] == '!') {
            /* Text, maybe with CDATA sections. tfsxml needs more data at the end of the content. tinyxml2 ends a DOCTYPE at the first ">", even in the
             * internal subset or in a quoted string */
            do {
                result = tfsxml_text(&priv, &s);
            } while (result > 0 && HasMore());
            if (!result && s.len) {
                if (s.flags & TFSXML_ENCODED) {
                    AddTexts(start, p, p + s.len);
                }
                else {
                    AddText(start, p, p + s.len, textFlags, false);
                }
                p += s.len;
                continue;
            }
            if (result > 0 || !strncmp(p + 1, "!DOCTYPE", 8)) {
                p = Tail(result > 0 ? start : p);
                continue;
            }
        }
        do {
            result = tfsxml_next(&priv, &s);
        } while (result > 0 && HasMore());
        if (result > 0) {
            p = Tail(p);
            continue;
        }
        *p = '\0';
        if (nameEnd && nameEnd == s.buf + s.len && *nameEnd != '\n') {
            p = StartTag(p, nameEnd);
        }
        else if (p[1] == '!' || p[1] == '?') {
            p = Markup();
        }
        else {
            p = ParseTag(p);
        }
    }
}

/* Last complete node at the document level */
XMLNode* TfsxmlParser::LastTop() const
{
    XMLNode* node = last;
    for (const XMLNode* element = parent; element != doc; element = element->_parent) {
        node = element->_prev;
    }
    return node;
}

/* Content parsed without tfsxml up to the end of the next tag */
char* TfsxmlParser::Tail(char* p)
{
    for (;;) {
        char* q = tfsxml_skip_whitespaces(p);
        char* e;
        if (q == end) {
            if (parent != doc) {
                Error(XML_ERROR_PARSING, parent->_place.pos); /* Element not closed */
            }
            return 0;
        }
        if (*q != '<') {
            char* const lt = strchr(q, '<');
            if (!lt || lt + 1 == end) {
                Error(lt ? XML_ERROR_PARSING : XML_ERROR_PARSING_TEXT, q);
                return 0;
            }
            AddText(p, q, lt, textFlags | entityFlags, false);
            q = lt;
        }
        *q = '\0'; /* End of the previous text */
        if (q[1] == '?') {
            e = tfsxml_search(q + 2, end, "?>");
            if (!e) {
                Error(XML_ERROR_PARSING_DECLARATION, q);
                return 0;
            }
            if (!AddDeclaration(q, e)) {
                return 0;
            }
            p = e + 2;
        }
        else if (!strncmp(q + 1, "!--", 3)) {
            e = tfsxml_search(q + 4, end, "-->");
            if (!e) {
                Error(XML_ERROR_PARSING_COMMENT, q);
                return 0;
            }
            Add<XMLComment>(q + 4, q, e);
            p = e + 3;
        }
        else if (!strncmp(q + 1, "![CDATA[", 8)) {
            e = tfsxml_search(q + 9, end, "]]>");
            if (!e) {
                Error(XML_ERROR_PARSING_CDATA, q);
                return 0;
            }
            AddText(q + 9, q, e, rawFlags, true);
            p = e + 3;
        }
        else if (q[1] == '!') {
            e = strchr(q + 2, '>');
            if (!e) {
                Error(XML_ERROR_PARSING_UNKNOWN, q);
                return 0;
            }
            Add<XMLUnknown>(q + 2, q, e);
            p = e + 1;
        }
        else {
            return ParseTag(q);
        }
    }
}

/* Markup from tfsxml which is not a tag */
char* TfsxmlParser::Markup()
{
    char* const p = (char*)s.buf;
    char* const e = p + s.len; /* ">" */
    if (*p == '?') {
        if (!AddDeclaration(p - 1, e - 1)) {
            return 0;
        }
    }
    else if (s.len >= 3 && p[1] == '-' && p[2] == '-') {
        Add<XMLComment>(p + 3, p - 1, e - 2);
    }
    else {
        Add<XMLUnknown>(p + 1, p - 1, e);
    }
    return e + 1;
}

/* Attribute of the current tag, return false if the name is already used */
TFSXML_FORCEINLINE bool TfsxmlParser::AddAttribute(char* name, char* nameEnd, char* value, char* valueEnd, unsigned flags)
{
    const size_t len = (size_t)(nameEnd - name);
    const unsigned long long hash = 1ULL << (((unsigned char)name[0] + (unsigned char)nameEnd[-1] * 4 + len) & 63);
    if ((attrHashes & hash) && IsUsed(name, len)) {
        return false;
    }
    attrHashes |= hash;
    attrCount++;
    EndName(nameEnd);
    *valueEnd = '\0';
    XMLAttribute* const attribute = new (doc->Alloc(sizeof(XMLAttribute))) XMLAttribute(doc, name, value, flags);
    *nextAttr = attribute;
    nextAttr = &attribute->_next;
    return true;
}

/* Start tag from tfsxml */
TFSXML_FORCEINLINE char* TfsxmlParser::StartTag(char* lt, char* nameEnd)
{
    char* p = nameEnd;
    firstAttr = 0;
    ResetAttributes();
    for (;;) {
        /* tinyxml2 needs a name, "=" and a quoted value, the end of the tag is checked by ParseAttributes() */
        int result;
        do {
            result = tfsxml_attr(&priv, &s, &v);
        } while (result > 0 && HasMore());
        if (result) {
            break;
        }
        char* const attr = (char*)s.buf;
        char* const attrEnd = attr + s.len;
        char* const value = (char*)v.buf;
        char* q = tfsxml_skip_whitespaces(attrEnd);
        if (!TFSXML_IS(*attr, TFSXML_NAME_START) || tfsxml_name_end(attr) != attrEnd) {
            break;
        }
        q = tfsxml_skip_whitespaces(q + 1); /* After "=", else the value is not after a quote at this place */
        if ((*q != '"' && *q != '\'') || q + 1 != value || !AddAttribute(attr, attrEnd, value, value + v.len, rawFlags | (v.flags & TFSXML_ENCODED ? entityFlags : 0))) {
            break;
        }
        p = value + v.len + 1;
    }
    return ParseAttributes(lt, lt + 1, nameEnd, p, XMLElement::OPEN);
}

/* Tag parsed as tinyxml2 does */
char* TfsxmlParser::ParseTag(char* lt)
{
    char* p = tfsxml_skip_whitespaces(lt + 1);
    XMLElement::ElementClosingType closingType = XMLElement::OPEN;
    if (*p == '/') {
        closingType = XMLElement::CLOSING;
        p++;
    }
    if (!TFSXML_IS(*p, TFSXML_NAME_START)) {
        Error(XML_ERROR_PARSING, lt);
        return 0;
    }
    char* const nameEnd = tfsxml_name_end(p);
    firstAttr = 0;
    ResetAttributes();
    if (*nameEnd == '\n') {
        EndName(nameEnd); /* Now, because it is before the attributes */
        return ParseAttributes(lt, p, nameEnd, nameEnd + 1, closingType);
    }
    return ParseAttributes(lt, p, nameEnd, nameEnd, closingType);
}

/* Same, after the name or an attribute */
char* TfsxmlParser::ParseAttributes(char* lt, char* name, char* nameEnd, char* p, XMLElement::ElementClosingType closingType)
{
    for (;;) {
        p = tfsxml_skip_whitespaces(p);
        if (*p == '>') {
            p++;
            break;
        }
        if (*p == '/' && p[1] == '>') {
            closingType = XMLElement::CLOSED; /* Also for "</a/>" */
            p += 2;
            break;
        }
        char* const attr = p;
        char* value = 0;
        if (TFSXML_IS(*p, TFSXML_NAME_START)) {
            char* const attrEnd = tfsxml_name_end(p);
            p = tfsxml_skip_whitespaces(attrEnd);
            if (*p == '=') {
                p = tfsxml_skip_whitespaces(p + 1);
                if (*p == '"' || *p == '\'') {
                    value = p + 1;
                    p = strchr(value, *p);
                    if (!p || !AddAttribute(attr, attrEnd, value, p, rawFlags | entityFlags)) {
                        value = 0;
                    }
                }
            }
            if (value) {
                p++;
                continue;
            }
        }
        else if (p != end) {
            Error(XML_ERROR_PARSING_ELEMENT, lt);
            return 0;
        }
        const std::string elementName(name, nameEnd);
        if (attr == end) {
            Error(XML_ERROR_PARSING_ELEMENT, lt, "XMLElement name=%s", elementName.c_str());
        }
        else {
            Error(XML_ERROR_PARSING_ATTRIBUTE, attr, "XMLElement name=%s", elementName.c_str());
        }
        return 0;
    }

    if (closingType != XMLElement::CLOSING) {
        return AddElement(lt, name, nameEnd, p, closingType);
    }
    if (parent == doc) {
        return 0; /* tinyxml2 ends the parsing without error */
    }
    const size_t len = (size_t)(nameEnd - name);
    if (strncmp(parent->_value, name, len) || parent->_value[len]) {
        Error(XML_ERROR_MISMATCHED_ELEMENT, parent->_place.pos, "XMLElement name=%s", parent->_value);
        return 0;
    }
    EndElement();
    return p;
}

void TfsxmlParser::EndElement()
{
    if (last) {
        parent->_firstChild->_prev = last; /* See XMLNode::LastChild() */
    }
    last = parent;
    next = &parent->_next;
    parent = parent->_parent;
    depth--;
}

/* Names are ended by NUL in the parsed content, a replaced LF is still needed for the line numbers */
void TfsxmlParser::EndName(char* nameEnd)
{
    if (*nameEnd == '\n') {
        AddLine(nameEnd);
    }
    *nameEnd = '\0';
}

TFSXML_NOINLINE void TfsxmlParser::AddLine(const char* lf)
{
    doc->_endedLines.push_back(lf);
}

void TfsxmlParser::ResetAttributes()
{
    nextAttr = &firstAttr;
    attrHashes = 0;
    attrCount = 0;
    nextAttrName = 0;
}

bool TfsxmlParser::IsUsed(const char* name, size_t len)
{
    if (attrCount <= 32) {
        for (const XMLAttribute* a = firstAttr; a; a = a->_next) {
            if (!strncmp(a->_name, name, len) && !a->_name[len]) {
                return true;
            }
        }
        return false;
    }

    /* Lot of attributes: comparing with all of them would be too slow */
    if (!nextAttrName) {
        attrNames.clear();
        nextAttrName = &firstAttr;
    }
    for (; *nextAttrName; nextAttrName = &(*nextAttrName)->_next) {
        attrNames.insert((*nextAttrName)->_name);
    }
    return attrNames.count(std::string(name, len)) != 0;
}

/* Text from tfsxml: CDATA sections are separate nodes, whitespace only texts are ignored */
void TfsxmlParser::AddTexts(char* start, char* pos, char* e)
{
    for (;;) {
        /* tfsxml provides only complete CDATA sections */
        char* const lt = (char*)memchr(pos, '<', (size_t)(e - pos));
        char* const textEnd = lt ? lt : e;
        if (pos < textEnd) {
            AddText(start, pos, textEnd, textFlags | entityFlags, false);
        }
        if (!lt) {
            return;
        }
        char* const cdataEnd = tfsxml_search(lt + 9, e, "]]>");
        *lt = '\0';
        AddText(lt + 9, lt, cdataEnd, rawFlags, true);
        start = cdataEnd + 3;
        pos = tfsxml_skip_whitespaces(start);
    }
}

/* Declarations are accepted only at the document level before any other node */
bool TfsxmlParser::AddDeclaration(char* lt, char* e)
{
    if (parent != doc || (last && last->_type != XMLNode::TFSXML_DECLARATION)) {
        *e = '\0';
        Error(XML_ERROR_PARSING_DECLARATION, lt, "XMLDeclaration value=%s", doc->Decode(lt + 2, (size_t)(e - lt) - 2, rawFlags));
        return false;
    }
    Add<XMLDeclaration>(lt + 2, lt, e);
    return true;
}

/* Comment, declaration or unknown node */
template<class T>
void TfsxmlParser::Add(char* start, char* pos, char* e)
{
    *e = '\0';
    Link(new (doc->Alloc(sizeof(T))) T(parent, last, start, (size_t)(e - start), pos, rawFlags));
}

void TfsxmlParser::Link(XMLNode* node)
{
    *next = node;
    next = &node->_next;
    last = node;
}

void TfsxmlParser::Error(XMLError error, const char* pos, const char* format, const char* arg)
{
    TfsxmlLines lines(begin, doc->_endedLines);
    doc->SetError(error, lines.At(pos), format, arg);
}

/** -------------------------------------------------------------------------
        XMLUtil
------------------------------------------------------------------------- **/

const char* XMLUtil::writeBoolTrue = "true";
const char* XMLUtil::writeBoolFalse = "false";

const char* XMLUtil::SkipWhiteSpace(const char* p, int* curLineNumPtr)
{
    while (IsWhiteSpace(*p)) {
        if (curLineNumPtr && *p == '\n') {
            ++*curLineNumPtr;
        }
        ++p;
    }
    return p;
}

const char* XMLUtil::ReadBOM(const char* p, bool* hasBOM)
{
    *hasBOM = (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF;
    return *hasBOM ? p + 3 : p;
}

const char* XMLUtil::GetCharacterRef(const char* p, char* value, int* length)
{
    *length = 0;
    if (p[1] == '#' && p[2]) {
        tfsxml_reference_cache cache = { 0, { false, false } };
        return tfsxml_character_reference(p, p + strlen(p), value, length, cache);
    }
    return p + 1;
}

void XMLUtil::ConvertUTF32ToUTF8(unsigned long input, char* output, int* length)
{
    if (input < 0x80) {
        *length = 1;
        output[0] = (char)input;
    }
    else if (input < 0x800) {
        *length = 2;
        output[0] = (char)(0xC0 | (input >> 6));
        output[1] = (char)(0x80 | (input & 0x3F));
    }
    else if (input < 0x10000) {
        *length = 3;
        output[0] = (char)(0xE0 | (input >> 12));
        output[1] = (char)(0x80 | ((input >> 6) & 0x3F));
        output[2] = (char)(0x80 | (input & 0x3F));
    }
    else if (input < 0x200000) {
        *length = 4;
        output[0] = (char)(0xF0 | (input >> 18));
        output[1] = (char)(0x80 | ((input >> 12) & 0x3F));
        output[2] = (char)(0x80 | ((input >> 6) & 0x3F));
        output[3] = (char)(0x80 | (input & 0x3F));
    }
    else {
        *length = 0;
    }
}

void XMLUtil::ToStr(int v, char* buffer, int bufferSize)       { snprintf(buffer, (size_t)bufferSize, "%d", v); }
void XMLUtil::ToStr(unsigned v, char* buffer, int bufferSize)  { snprintf(buffer, (size_t)bufferSize, "%u", v); }
void XMLUtil::ToStr(bool v, char* buffer, int bufferSize)      { snprintf(buffer, (size_t)bufferSize, "%s", v ? writeBoolTrue : writeBoolFalse); }
void XMLUtil::ToStr(float v, char* buffer, int bufferSize)     { snprintf(buffer, (size_t)bufferSize, "%.8g", v); }
void XMLUtil::ToStr(double v, char* buffer, int bufferSize)    { snprintf(buffer, (size_t)bufferSize, "%.17g", v); }
void XMLUtil::ToStr(int64_t v, char* buffer, int bufferSize)   { snprintf(buffer, (size_t)bufferSize, "%lld", (long long)v); }

bool XMLUtil::ToInt(const char* str, int* value)            { return TFSXML_SSCANF(str, "%d", value) == 1; }
bool XMLUtil::ToUnsigned(const char* str, unsigned* value)  { return TFSXML_SSCANF(str, "%u", value) == 1; }
bool XMLUtil::ToFloat(const char* str, float* value)        { return TFSXML_SSCANF(str, "%f", value) == 1; }
bool XMLUtil::ToDouble(const char* str, double* value)      { return TFSXML_SSCANF(str, "%lf", value) == 1; }

bool XMLUtil::ToBool(const char* str, bool* value)
{
    int i = 0;
    if (ToInt(str, &i)) {
        *value = i != 0;
        return true;
    }
    if (StringEqual(str, "true")) {
        *value = true;
        return true;
    }
    if (StringEqual(str, "false")) {
        *value = false;
        return true;
    }
    return false;
}

bool XMLUtil::ToInt64(const char* str, int64_t* value)
{
    long long v = 0;
    if (TFSXML_SSCANF(str, "%lld", &v) == 1) {
        *value = (int64_t)v;
        return true;
    }
    return false;
}

void XMLUtil::SetBoolSerialization(const char* writeTrue, const char* writeFalse)
{
    writeBoolTrue = writeTrue ? writeTrue : "true";
    writeBoolFalse = writeFalse ? writeFalse : "false";
}

/** -------------------------------------------------------------------------
        XMLNode
------------------------------------------------------------------------- **/

void XMLNode::Decode() const
{
    _value = GetDocument()->Decode((char*)_value, _valueLen == UINT_MAX ? strlen(_value) : _valueLen, _flags);
    _flags = 0;
}

const XMLDocument* XMLNode::GetDocument() const
{
    const XMLNode* node = this;
    while (node->_parent) {
        node = node->_parent;
    }
    return static_cast<const XMLDocument*>(node);
}

int XMLNode::GetLineNum() const
{
    if (_type == TFSXML_DOCUMENT) {
        return static_cast<const XMLDocument*>(this)->_parseLineNum;
    }
    GetDocument()->SetLineNums();
    return _place.line;
}

const XMLElement* XMLNode::FindElement(const XMLNode* node, const char* name)
{
    for (; node; node = node->_next) {
        if (node->_type == TFSXML_ELEMENT && !strcmp(node->_value, name)) {
            return static_cast<const XMLElement*>(node);
        }
    }
    return 0;
}

const XMLElement* XMLNode::LastChildElement(const char* name) const
{
    for (const XMLNode* node = LastChild(); node; node = node->PreviousSibling()) {
        if (node->_type == TFSXML_ELEMENT && (!name || !strcmp(node->_value, name))) {
            return static_cast<const XMLElement*>(node);
        }
    }
    return 0;
}

const XMLElement* XMLNode::PreviousSiblingElement(const char* name) const
{
    for (const XMLNode* node = PreviousSibling(); node; node = node->PreviousSibling()) {
        if (node->_type == TFSXML_ELEMENT && (!name || !strcmp(node->_value, name))) {
            return static_cast<const XMLElement*>(node);
        }
    }
    return 0;
}

bool XMLNode::Accept(XMLVisitor* visitor) const
{
    switch (_type) {
        case TFSXML_DOCUMENT: {
            const XMLDocument& document = *static_cast<const XMLDocument*>(this);
            if (visitor->VisitEnter(document)) {
                for (const XMLNode* node = _firstChild; node && node->Accept(visitor); node = node->_next) {
                }
            }
            return visitor->VisitExit(document);
        }
        case TFSXML_ELEMENT: {
            const XMLElement& element = *static_cast<const XMLElement*>(this);
            if (visitor->VisitEnter(element, element._rootAttribute)) {
                for (const XMLNode* node = _firstChild; node && node->Accept(visitor); node = node->_next) {
                }
            }
            return visitor->VisitExit(element);
        }
        case TFSXML_TEXT:           return visitor->Visit(*static_cast<const XMLText*>(this));
        case TFSXML_COMMENT:        return visitor->Visit(*static_cast<const XMLComment*>(this));
        case TFSXML_DECLARATION:    return visitor->Visit(*static_cast<const XMLDeclaration*>(this));
        default:                    return visitor->Visit(*static_cast<const XMLUnknown*>(this));
    }
}

/** -------------------------------------------------------------------------
        XMLAttribute
------------------------------------------------------------------------- **/

void XMLAttribute::Decode() const
{
    _value = _document->Decode((char*)_value, strlen(_value), _flags);
    _flags = 0;
}

int XMLAttribute::GetLineNum() const
{
    _document->SetLineNums();
    return _line;
}

XMLError XMLAttribute::QueryIntValue(int* value) const          { return XMLUtil::ToInt(Value(), value) ? XML_SUCCESS : XML_WRONG_ATTRIBUTE_TYPE; }
XMLError XMLAttribute::QueryUnsignedValue(unsigned* value) const { return XMLUtil::ToUnsigned(Value(), value) ? XML_SUCCESS : XML_WRONG_ATTRIBUTE_TYPE; }
XMLError XMLAttribute::QueryInt64Value(int64_t* value) const    { return XMLUtil::ToInt64(Value(), value) ? XML_SUCCESS : XML_WRONG_ATTRIBUTE_TYPE; }
XMLError XMLAttribute::QueryBoolValue(bool* value) const        { return XMLUtil::ToBool(Value(), value) ? XML_SUCCESS : XML_WRONG_ATTRIBUTE_TYPE; }
XMLError XMLAttribute::QueryDoubleValue(double* value) const    { return XMLUtil::ToDouble(Value(), value) ? XML_SUCCESS : XML_WRONG_ATTRIBUTE_TYPE; }
XMLError XMLAttribute::QueryFloatValue(float* value) const      { return XMLUtil::ToFloat(Value(), value) ? XML_SUCCESS : XML_WRONG_ATTRIBUTE_TYPE; }

/** -------------------------------------------------------------------------
        XMLElement
------------------------------------------------------------------------- **/

const XMLAttribute* XMLElement::FindAttribute(const char* name) const
{
    for (const XMLAttribute* a = _rootAttribute; a; a = a->_next) {
        if (!strcmp(a->_name, name)) {
            return a;
        }
    }
    return 0;
}

const char* XMLElement::Attribute(const char* name, const char* value) const
{
    const XMLAttribute* a = FindAttribute(name);
    if (!a || (value && !XMLUtil::StringEqual(a->Value(), value))) {
        return 0;
    }
    return a->Value();
}

XMLError XMLElement::QueryIntAttribute(const char* name, int* value) const
{
    const XMLAttribute* a = FindAttribute(name);
    return a ? a->QueryIntValue(value) : XML_NO_ATTRIBUTE;
}

XMLError XMLElement::QueryUnsignedAttribute(const char* name, unsigned int* value) const
{
    const XMLAttribute* a = FindAttribute(name);
    return a ? a->QueryUnsignedValue(value) : XML_NO_ATTRIBUTE;
}

XMLError XMLElement::QueryInt64Attribute(const char* name, int64_t* value) const
{
    const XMLAttribute* a = FindAttribute(name);
    return a ? a->QueryInt64Value(value) : XML_NO_ATTRIBUTE;
}

XMLError XMLElement::QueryBoolAttribute(const char* name, bool* value) const
{
    const XMLAttribute* a = FindAttribute(name);
    return a ? a->QueryBoolValue(value) : XML_NO_ATTRIBUTE;
}

XMLError XMLElement::QueryDoubleAttribute(const char* name, double* value) const
{
    const XMLAttribute* a = FindAttribute(name);
    return a ? a->QueryDoubleValue(value) : XML_NO_ATTRIBUTE;
}

XMLError XMLElement::QueryFloatAttribute(const char* name, float* value) const
{
    const XMLAttribute* a = FindAttribute(name);
    return a ? a->QueryFloatValue(value) : XML_NO_ATTRIBUTE;
}

XMLError XMLElement::QueryStringAttribute(const char* name, const char** value) const
{
    const XMLAttribute* a = FindAttribute(name);
    if (!a) {
        return XML_NO_ATTRIBUTE;
    }
    *value = a->Value();
    return XML_SUCCESS;
}

XMLError XMLElement::QueryIntText(int* ival) const
{
    const char* t = GetText();
    return !t ? XML_NO_TEXT_NODE : XMLUtil::ToInt(t, ival) ? XML_SUCCESS : XML_CAN_NOT_CONVERT_TEXT;
}

XMLError XMLElement::QueryUnsignedText(unsigned* uval) const
{
    const char* t = GetText();
    return !t ? XML_NO_TEXT_NODE : XMLUtil::ToUnsigned(t, uval) ? XML_SUCCESS : XML_CAN_NOT_CONVERT_TEXT;
}

XMLError XMLElement::QueryInt64Text(int64_t* ival) const
{
    const char* t = GetText();
    return !t ? XML_NO_TEXT_NODE : XMLUtil::ToInt64(t, ival) ? XML_SUCCESS : XML_CAN_NOT_CONVERT_TEXT;
}

XMLError XMLElement::QueryBoolText(bool* bval) const
{
    const char* t = GetText();
    return !t ? XML_NO_TEXT_NODE : XMLUtil::ToBool(t, bval) ? XML_SUCCESS : XML_CAN_NOT_CONVERT_TEXT;
}

XMLError XMLElement::QueryDoubleText(double* dval) const
{
    const char* t = GetText();
    return !t ? XML_NO_TEXT_NODE : XMLUtil::ToDouble(t, dval) ? XML_SUCCESS : XML_CAN_NOT_CONVERT_TEXT;
}

XMLError XMLElement::QueryFloatText(float* fval) const
{
    const char* t = GetText();
    return !t ? XML_NO_TEXT_NODE : XMLUtil::ToFloat(t, fval) ? XML_SUCCESS : XML_CAN_NOT_CONVERT_TEXT;
}

/** -------------------------------------------------------------------------
        XMLDocument
------------------------------------------------------------------------- **/

static const char* const tfsxml_error_names[XML_ERROR_COUNT] = {
    "XML_SUCCESS",
    "XML_NO_ATTRIBUTE",
    "XML_WRONG_ATTRIBUTE_TYPE",
    "XML_ERROR_FILE_NOT_FOUND",
    "XML_ERROR_FILE_COULD_NOT_BE_OPENED",
    "XML_ERROR_FILE_READ_ERROR",
    "UNUSED_XML_ERROR_ELEMENT_MISMATCH",
    "XML_ERROR_PARSING_ELEMENT",
    "XML_ERROR_PARSING_ATTRIBUTE",
    "UNUSED_XML_ERROR_IDENTIFYING_TAG",
    "XML_ERROR_PARSING_TEXT",
    "XML_ERROR_PARSING_CDATA",
    "XML_ERROR_PARSING_COMMENT",
    "XML_ERROR_PARSING_DECLARATION",
    "XML_ERROR_PARSING_UNKNOWN",
    "XML_ERROR_EMPTY_DOCUMENT",
    "XML_ERROR_MISMATCHED_ELEMENT",
    "XML_ERROR_PARSING",
    "XML_CAN_NOT_CONVERT_TEXT",
    "XML_NO_TEXT_NODE",
    "XML_ELEMENT_DEPTH_EXCEEDED",
};

XMLDocument::XMLDocument(bool processEntities, Whitespace whitespaceMode) :
    XMLNode(TFSXML_DOCUMENT, 0, 0, 0, 0, 0, 0),
    _writeBOM(false),
    _processEntities(processEntities),
    _whitespaceMode(whitespaceMode),
    _errorID(XML_SUCCESS),
    _errorLineNum(0),
    _errorText(""),
    _parseLineNum(0),
    _charBuffer(0),
    _hasLineNums(false),
    _locked(false),
    _lastBlock(0),
    _blockCount(0),
    _blockPos(0),
    _blockLeft(0)
{
}

XMLDocument::~XMLDocument()
{
    FreeAll();
    delete[] _charBuffer;
}

void XMLDocument::Clear()
{
    _firstChild = 0;
    FreeAll();
    ClearError();
    delete[] _charBuffer;
    _charBuffer = 0;
    _endedLines.clear();
    _hasLineNums.store(false, std::memory_order_relaxed);
}

XMLError XMLDocument::Parse(const char* xml, size_t nBytes)
{
    Clear();
    if (!nBytes || !xml || !*xml) {
        SetError(XML_ERROR_EMPTY_DOCUMENT, 0, 0);
        return _errorID;
    }
    if (nBytes == (size_t)(-1)) {
        nBytes = strlen(xml);
    }
    _charBuffer = new char[nBytes + 8];
    ParseBuffer(xml, nBytes, false);
    return _errorID;
}

XMLError XMLDocument::LoadFile(const char* filename)
{
    if (!filename) {
        SetError(XML_ERROR_FILE_COULD_NOT_BE_OPENED, 0, "filename=<null>");
        return _errorID;
    }
    Clear();
    FILE* fp;
#if defined(_MSC_VER)
    if (fopen_s(&fp, filename, "rb")) {
        fp = 0;
    }
#else
    fp = fopen(filename, "rb");
#endif
    if (!fp) {
        SetError(XML_ERROR_FILE_NOT_FOUND, 0, "filename=%s", filename);
        return _errorID;
    }
    LoadFile(fp);
    fclose(fp);
    return _errorID;
}

XMLError XMLDocument::LoadFile(FILE* fp)
{
    Clear();
    fseek(fp, 0, SEEK_SET);
    if (fgetc(fp) == EOF && ferror(fp)) {
        SetError(XML_ERROR_FILE_READ_ERROR, 0, 0);
        return _errorID;
    }
    fseek(fp, 0, SEEK_END);
    const long fileLength = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (fileLength == -1L || (unsigned long)fileLength >= (size_t)-1) {
        SetError(XML_ERROR_FILE_READ_ERROR, 0, 0);
        return _errorID;
    }
    if (!fileLength) {
        SetError(XML_ERROR_EMPTY_DOCUMENT, 0, 0);
        return _errorID;
    }
    const size_t size = (size_t)fileLength;
    _charBuffer = new char[size + 8];
    if (fread(_charBuffer, 1, size, fp) != size) {
        SetError(XML_ERROR_FILE_READ_ERROR, 0, 0);
        return _errorID;
    }
    ParseBuffer(_charBuffer, size, true);
    return _errorID;
}

XMLError XMLDocument::SaveFile(const char* filename, bool compact)
{
    if (!filename) {
        SetError(XML_ERROR_FILE_COULD_NOT_BE_OPENED, 0, "filename=<null>");
        return _errorID;
    }
    FILE* fp;
#if defined(_MSC_VER)
    if (fopen_s(&fp, filename, "w")) {
        fp = 0;
    }
#else
    fp = fopen(filename, "w");
#endif
    if (!fp) {
        SetError(XML_ERROR_FILE_COULD_NOT_BE_OPENED, 0, "filename=%s", filename);
        return _errorID;
    }
    SaveFile(fp, compact);
    fclose(fp);
    return _errorID;
}

XMLError XMLDocument::SaveFile(FILE* fp, bool compact)
{
    ClearError();
    XMLPrinter stream(fp, compact);
    Print(&stream);
    return _errorID;
}

/* Parsing of the content, copied in _charBuffer (nBytes + 8 bytes) if it is not already there. Content after a NUL is ignored */
void XMLDocument::ParseBuffer(const char* xml, size_t nBytes, bool keepOnError)
{
    /* By small parts, for having the data in the cache of the processor */
    size_t size = 0;
    bool hasCR = false;
    while (size < nBytes) {
        const size_t part = nBytes - size < 8192 ? nBytes - size : 8192;
        const char* const partEnd = xml + size + part;
        const char* p = tfsxml_find(xml + size, partEnd, '\0', hasCR ? '\0' : '\r');
        if (p != partEnd && *p == '\r') {
            hasCR = true;
            p = tfsxml_find(p, partEnd, '\0', '\0');
        }
        if (xml != _charBuffer) {
            memcpy(_charBuffer + size, xml + size, part);
        }
        size = (size_t)(p - xml);
        if (p != partEnd) {
            break; /* NUL */
        }
    }
    memset(_charBuffer + size, '\0', 8);

    _parseLineNum = 1;
    TfsxmlParser parser(this, _charBuffer, _charBuffer + size, hasCR);
    parser.Run();
    if (Error() && !keepOnError) {
        _firstChild = 0;
        FreeAll();
        return;
    }

    /* Complete nodes at the document level, tinyxml2 LoadFile() keeps them if there is an error */
    XMLNode* const last = parser.LastTop();
    if (last) {
        last->_next = 0;
        _firstChild->_prev = last;
    }
    else {
        _firstChild = 0;
    }
}

void XMLDocument::Print(XMLPrinter* streamer) const
{
    if (streamer) {
        Accept(streamer);
    }
    else {
        XMLPrinter stdoutStreamer(stdout);
        Accept(&stdoutStreamer);
    }
}

void XMLDocument::ClearError()
{
    _errorID = XML_SUCCESS;
    _errorLineNum = 0;
    _errorText = "Error=XML_SUCCESS ErrorID=0 (0x0) Line number=0";
}

void XMLDocument::SetError(XMLError error, int lineNum, const char* format, ...)
{
    char buffer[1000];
    _errorID = error;
    _errorLineNum = lineNum;
    snprintf(buffer, sizeof(buffer), "Error=%s ErrorID=%d (0x%x) Line number=%d", ErrorIDToName(error), (int)error, (unsigned)error, lineNum);
    if (format) {
        size_t len = strlen(buffer);
        snprintf(buffer + len, sizeof(buffer) - len, ": ");
        len = strlen(buffer);
        va_list va;
        va_start(va, format);
        vsnprintf(buffer + len, sizeof(buffer) - len, format, va);
        va_end(va);
    }
    _errorStr = buffer;
    _errorText = _errorStr.c_str();
}

const char* XMLDocument::ErrorIDToName(XMLError errorID)
{
    return (unsigned)errorID < XML_ERROR_COUNT ? tfsxml_error_names[errorID] : "";
}

const char* XMLDocument::ErrorName() const
{
    return ErrorIDToName(_errorID);
}

const char* XMLDocument::ErrorStr() const
{
    return _errorText;
}

void XMLDocument::PrintError() const
{
    printf("%s\n", ErrorStr());
}

/* Memory for nodes, attributes and values not decoded in _charBuffer, freed when the document is cleared */
TFSXML_NOINLINE void XMLDocument::AllocBlock() const
{
    _blockLeft = ((size_t)16384 << (_blockCount < 24 ? _blockCount / 4 : 6)) - sizeof(TfsxmlBlock);
    _blockCount++;
    _blockPos = NewBlock(_blockLeft);
}

/* Each block starts with a link to the previous one */
char* XMLDocument::NewBlock(size_t size) const
{
    TfsxmlBlock* const block = (TfsxmlBlock*)new char[sizeof(TfsxmlBlock) + size];
    block->previous = _lastBlock;
    _lastBlock = block;
    return (char*)(block + 1);
}

char* XMLDocument::AllocValue(size_t size) const
{
    const TfsxmlLock lock(_locked);
    return size > 4096 ? NewBlock(size) : (char*)Alloc(size); /* The current block is still used after a big value */
}

void XMLDocument::FreeAll()
{
    while (_lastBlock) {
        TfsxmlBlock* const block = _lastBlock;
        _lastBlock = block->previous;
        delete[] (char*)block;
    }
    _blockCount = 0;
    _blockPos = 0;
    _blockLeft = 0;
}

/* Raw content decoded as tinyxml2 does. It is decoded in _charBuffer, because the result is never longer. Except if the count of LF may change, it is used
 * by SetLineNums(): the decoding continues in a copy */
const char* XMLDocument::Decode(char* start, size_t len, unsigned flags) const
{
    const char* const end = start + len;
    const char* p = start;
    char* q = start; /* Never after p */
    char* copy = 0;
    tfsxml_reference_cache references = { 0, { false, false } };
    const bool hasCR = (flags & TFSXML_CR) && memchr(start, '\r', len);
    if (hasCR || (flags & TFSXML_COLLAPSE)) {
        q = copy = CopyValue(start, start, start, end);
    }
    while (p < end) {
        /* Characters which are not decoded */
        const char* next = p;
        if (hasCR) {
            while (next < end && *next != '\r' && *next != '\n' && (*next != '&' || !(flags & TFSXML_ENTITIES))) {
                next++;
            }
        }
        else {
            next = (flags & TFSXML_ENTITIES) ? tfsxml_find(p, end, '&', '&') : end;
        }
        if (q != p) {
            memmove(q, p, (size_t)(next - p));
        }
        q += next - p;
        p = next;
        if (p == end) {
            break;
        }

        if (*p != '&') {
            p += p[1] == (*p == '\r' ? '\n' : '\r') ? 2 : 1;
            *q++ = '\n';
            continue;
        }
        char value[4] = { '&' }; /* Kept if the reference is invalid */
        int length = 1;
        bool isSame = true; /* Same count of LF */
        if (p[1] == '#') {
            next = tfsxml_character_reference(p, end, value, &length, references);
            if (next) {
                isSame = !memchr(p, '\n', (size_t)(next - p)) && (length != 1 || *value != '\n');
            }
        }
        else {
            next = tfsxml_entity(p, value);
            if (!next) {
                /* tinyxml2 6.2.0 skips the byte at this position of its in-place output, which keeps the original byte */
                *value = *q;
                isSame = *q != '\n';
            }
        }
        if (!next) {
            next = p + 1;
            length = 1;
        }
        if (!isSame && !copy) {
            copy = CopyValue(start, q, p, end);
            q = copy + (q - start);
        }
        if (length == 1) {
            *q = *value;
        }
        else {
            memcpy(q, value, (size_t)length);
        }
        q += length;
        p = next;
    }
    if (!copy) {
        memset(q, '\0', (size_t)(end - q)); /* There may be LF in the replaced content */
        return start;
    }
    *q = '\0';
    return (flags & TFSXML_COLLAPSE) ? tfsxml_collapse(copy) : copy;
}

/* Copy of a value decoded up to p, the result is up to q */
char* XMLDocument::CopyValue(char* start, char* q, const char* p, const char* end) const
{
    const size_t size = (size_t)(end - start) + 1;
    char* const copy = AllocValue(size);
    memcpy(copy, start, size);
    memset(q, '\0', (size_t)(p - q)); /* Same count of LF as before the decoding */
    return copy;
}

void XMLDocument::SetLineNums() const
{
    if (_hasLineNums.load(std::memory_order_acquire)) {
        return;
    }
    const TfsxmlLock lock(_locked);
    if (_hasLineNums.load(std::memory_order_relaxed)) {
        return; /* By another thread */
    }
    TfsxmlLines lines(_charBuffer, _endedLines);
    const XMLNode* node = _firstChild;
    while (node) {
        node->_place.line = lines.At(node->_place.pos);
        if (const XMLElement* element = node->ToElement()) {
            for (const XMLAttribute* a = element->FirstAttribute(); a; a = a->Next()) {
                a->_line = lines.At(a->_name);
            }
        }
        /* Next one in the order of the content */
        const XMLNode* next = node->_firstChild;
        for (; node && !next; node = node->_parent) {
            next = node->_next;
        }
        node = next;
    }
    _hasLineNums.store(true, std::memory_order_release);
}

/** -------------------------------------------------------------------------
        XMLPrinter
------------------------------------------------------------------------- **/

XMLPrinter::XMLPrinter(FILE* file, bool compact, int depth) :
    _elementJustOpened(false),
    _firstElement(true),
    _fp(file),
    _depth(depth),
    _textDepth(-1),
    _processEntities(true),
    _compactMode(compact),
    _buffer(1, '\0')
{
}

void XMLPrinter::Print(const char* format, ...)
{
    va_list va;
    va_start(va, format);
    if (_fp) {
        vfprintf(_fp, format, va);
    }
    else {
        va_list va2;
        va_copy(va2, va);
        const int len = vsnprintf(0, 0, format, va2);
        va_end(va2);
        if (len > 0) {
            const size_t size = _buffer.size();
            _buffer.resize(size + (size_t)len);
            vsnprintf(&_buffer[size - 1], (size_t)len + 1, format, va);
        }
    }
    va_end(va);
}

void XMLPrinter::Write(const char* data, size_t size)
{
    if (_fp) {
        fwrite(data, 1, size, _fp);
    }
    else {
        _buffer.insert(_buffer.end() - 1, data, data + size);
    }
}

void XMLPrinter::Putc(char ch)
{
    if (_fp) {
        fputc(ch, _fp);
    }
    else {
        _buffer.insert(_buffer.end() - 1, ch);
    }
}

void XMLPrinter::PrintSpace(int depth)
{
    for (int i = 0; i < depth; i++) {
        Write("    ", 4);
    }
}

void XMLPrinter::PrintString(const char* p, bool restricted)
{
    if (!_processEntities) {
        return; /* tinyxml2 6.2.0 prints nothing */
    }
    const char* q = p;
    for (; *q; q++) {
        const char* entity;
        switch (*q) {
            case '&':  entity = "&amp;"; break;
            case '<':  entity = "&lt;"; break;
            case '>':  entity = "&gt;"; break;
            case '"':  entity = restricted ? 0 : "&quot;"; break;
            case '\'': entity = restricted ? 0 : "&apos;"; break;
            default:   entity = 0;
        }
        if (entity) {
            Write(p, (size_t)(q - p));
            Write(entity);
            p = q + 1;
        }
    }
    if (p < q) {
        Write(p, (size_t)(q - p));
    }
}

void XMLPrinter::PushHeader(bool writeBOM, bool writeDec)
{
    if (writeBOM) {
        Write("\xEF\xBB\xBF", 3);
    }
    if (writeDec) {
        PushDeclaration("xml version=\"1.0\"");
    }
}

void XMLPrinter::OpenElement(const char* name, bool compactMode)
{
    SealElementIfJustOpened();
    _stack.push_back(name);
    if (_textDepth < 0 && !_firstElement && !compactMode) {
        Putc('\n');
    }
    if (!compactMode) {
        PrintSpace(_depth);
    }
    Putc('<');
    Write(name);
    _elementJustOpened = true;
    _firstElement = false;
    _depth++;
}

void XMLPrinter::PushAttribute(const char* name, const char* value)
{
    Putc(' ');
    Write(name);
    Write("=\"", 2);
    PrintString(value, false);
    Putc('"');
}

void XMLPrinter::PushAttribute(const char* name, int v)       { char buf[200]; XMLUtil::ToStr(v, buf, sizeof(buf)); PushAttribute(name, buf); }
void XMLPrinter::PushAttribute(const char* name, unsigned v)  { char buf[200]; XMLUtil::ToStr(v, buf, sizeof(buf)); PushAttribute(name, buf); }
void XMLPrinter::PushAttribute(const char* name, int64_t v)   { char buf[200]; XMLUtil::ToStr(v, buf, sizeof(buf)); PushAttribute(name, buf); }
void XMLPrinter::PushAttribute(const char* name, bool v)      { char buf[200]; XMLUtil::ToStr(v, buf, sizeof(buf)); PushAttribute(name, buf); }
void XMLPrinter::PushAttribute(const char* name, double v)    { char buf[200]; XMLUtil::ToStr(v, buf, sizeof(buf)); PushAttribute(name, buf); }

void XMLPrinter::CloseElement(bool compactMode)
{
    _depth--;
    const char* name = _stack.empty() ? "" : _stack.back();
    if (!_stack.empty()) {
        _stack.pop_back();
    }
    if (_elementJustOpened) {
        Write("/>", 2);
    }
    else {
        if (_textDepth < 0 && !compactMode) {
            Putc('\n');
            PrintSpace(_depth);
        }
        Write("</", 2);
        Write(name);
        Putc('>');
    }
    if (_textDepth == _depth) {
        _textDepth = -1;
    }
    if (_depth == 0 && !compactMode) {
        Putc('\n');
    }
    _elementJustOpened = false;
}

void XMLPrinter::SealElementIfJustOpened()
{
    if (_elementJustOpened) {
        _elementJustOpened = false;
        Putc('>');
    }
}

void XMLPrinter::PushText(const char* text, bool cdata)
{
    _textDepth = _depth - 1;
    SealElementIfJustOpened();
    if (cdata) {
        Write("<![CDATA[", 9);
        Write(text);
        Write("]]>", 3);
    }
    else {
        PrintString(text, true);
    }
}

void XMLPrinter::PushText(int64_t value)   { char buf[200]; XMLUtil::ToStr(value, buf, sizeof(buf)); PushText(buf, false); }
void XMLPrinter::PushText(int value)       { char buf[200]; XMLUtil::ToStr(value, buf, sizeof(buf)); PushText(buf, false); }
void XMLPrinter::PushText(unsigned value)  { char buf[200]; XMLUtil::ToStr(value, buf, sizeof(buf)); PushText(buf, false); }
void XMLPrinter::PushText(bool value)      { char buf[200]; XMLUtil::ToStr(value, buf, sizeof(buf)); PushText(buf, false); }
void XMLPrinter::PushText(float value)     { char buf[200]; XMLUtil::ToStr(value, buf, sizeof(buf)); PushText(buf, false); }
void XMLPrinter::PushText(double value)    { char buf[200]; XMLUtil::ToStr(value, buf, sizeof(buf)); PushText(buf, false); }

void XMLPrinter::PushComment(const char* comment)
{
    SealElementIfJustOpened();
    if (_textDepth < 0 && !_firstElement && !_compactMode) {
        Putc('\n');
        PrintSpace(_depth);
    }
    _firstElement = false;
    Write("<!--", 4);
    Write(comment);
    Write("-->", 3);
}

void XMLPrinter::PushDeclaration(const char* value)
{
    SealElementIfJustOpened();
    if (_textDepth < 0 && !_firstElement && !_compactMode) {
        Putc('\n');
        PrintSpace(_depth);
    }
    _firstElement = false;
    Write("<?", 2);
    Write(value);
    Write("?>", 2);
}

void XMLPrinter::PushUnknown(const char* value)
{
    SealElementIfJustOpened();
    if (_textDepth < 0 && !_firstElement && !_compactMode) {
        Putc('\n');
        PrintSpace(_depth);
    }
    _firstElement = false;
    Write("<!", 2);
    Write(value);
    Putc('>');
}

bool XMLPrinter::VisitEnter(const XMLDocument& doc)
{
    _processEntities = doc.ProcessEntities();
    if (doc.HasBOM()) {
        PushHeader(true, false);
    }
    return true;
}

bool XMLPrinter::VisitEnter(const XMLElement& element, const XMLAttribute* attribute)
{
    const XMLElement* parentElem = element.Parent() ? element.Parent()->ToElement() : 0;
    OpenElement(element.Name(), parentElem ? CompactMode(*parentElem) : _compactMode);
    for (; attribute; attribute = attribute->Next()) {
        PushAttribute(attribute->Name(), attribute->Value());
    }
    return true;
}

bool XMLPrinter::VisitExit(const XMLElement& element)
{
    CloseElement(CompactMode(element));
    return true;
}

bool XMLPrinter::Visit(const XMLText& text)
{
    PushText(text.Value(), text.CData());
    return true;
}

bool XMLPrinter::Visit(const XMLComment& comment)
{
    PushComment(comment.Value());
    return true;
}

bool XMLPrinter::Visit(const XMLDeclaration& declaration)
{
    PushDeclaration(declaration.Value());
    return true;
}

bool XMLPrinter::Visit(const XMLUnknown& unknown)
{
    PushUnknown(unknown.Value());
    return true;
}

} /* namespace */

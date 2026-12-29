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

#include "tfsjson.h"
#include <stddef.h>

/*
 * priv flags :
 * 0: an element was announced by tfsjson_next, its value is not consumed
 * 1: an element was consumed at the current level, a comma is expected before the next one
 * 2: skipping is in progress and is inside a string
 * 4-17: skipping is in progress, count of brackets to close
 * 18-31: count of entered elements
 */
#define FLAG_IS_PENDING     (1U << 0)
#define FLAG_NEED_COMMA     (1U << 1)
#define FLAG_IS_IN_STRING   (1U << 2)
#define SKIP_ONE            (1U << 4)
#define SKIP_MASK           (0x3FFFU << 4)
#define DEPTH_ONE           (1U << 18)
#define DEPTH_MASK          (0x3FFFU << 18)

#define IS_SKIPPING (FLAG_IS_IN_STRING | SKIP_MASK)

/*
 * name / value flags :
 * 0: must be decoded
 * 1-3: type
 */
#define FLAG_MUST_BE_DECODED    (1U << 0)
#define TYPE_OFFSET             1

static void next_char(tfsjson_string* priv) {
    priv->buf++;
    priv->len--;
}

static void skip_spaces(tfsjson_string* priv) {
    while (priv->len
        && (*priv->buf == ' ' || *priv->buf == '\t' || *priv->buf == '\n' || *priv->buf == '\r')) {
        next_char(priv);
    }
}

static tfsjson_type_t type_from_char(char c) {
    switch (c) {
        case '{': return TFSJSON_OBJECT;
        case '[': return TFSJSON_ARRAY;
        case '"': return TFSJSON_STRING;
        case 't':
        case 'f': return TFSJSON_BOOLEAN;
        case 'n': return TFSJSON_NULL;
        default: return c == '-' || (c >= '0' && c <= '9') ? TFSJSON_NUMBER : TFSJSON_NONE;
    }
}

/* Go after the closing quote, must be after the opening quote
 * If need of more data, everything before the current position is analyzed */
static int skip_string_content(tfsjson_string* priv, unsigned* must_be_decoded) {
    while (priv->len) {
        switch (*priv->buf) {
            case '"': {
                next_char(priv);
                return 0;
            }
            case '\\': {
                if (priv->len == 1) {
                    return 1;
                }
                *must_be_decoded = FLAG_MUST_BE_DECODED;
                next_char(priv);
                break;
            }
            default: {
            }
        }
        next_char(priv);
    }
    return 1;
}

/* Get a string, must be at the opening quote */
static int get_string(tfsjson_string* priv, tfsjson_string* v) {
    unsigned must_be_decoded = 0;

    next_char(priv);
    v->buf = priv->buf;
    if (skip_string_content(priv, &must_be_decoded)) {
        return 1;
    }
    v->len = (unsigned)(priv->buf - v->buf) - 1;
    v->flags = must_be_decoded;
    return 0;
}

/* Get a number, a boolean or null */
static int get_literal(tfsjson_string* priv, tfsjson_string* v) {
    const char* expected = NULL;

    v->buf = priv->buf;
    v->flags = 0;
    switch (*priv->buf) {
        case 't': expected = "true"; break;
        case 'f': expected = "false"; break;
        case 'n': expected = "null"; break;
        default: {
        }
    }

    if (expected) {
        for (; *expected; expected++) {
            if (!priv->len) {
                return 1;
            }
            if (*priv->buf != *expected) {
                return -1;
            }
            next_char(priv);
        }
    }
    else {
        while (priv->len
            && ((*priv->buf >= '0' && *priv->buf <= '9')
                || *priv->buf == '-' || *priv->buf == '+' || *priv->buf == '.'
                || *priv->buf == 'e' || *priv->buf == 'E')) {
            next_char(priv);
        }
        if (!priv->len) {
            return 1; /* The number may continue */
        }
    }
    v->len = (unsigned)(priv->buf - v->buf);
    return 0;
}

/* Continue skipping until all brackets are closed */
static int skip_content(tfsjson_string* priv) {
    while (priv->flags & IS_SKIPPING) {
        if (priv->flags & FLAG_IS_IN_STRING) {
            unsigned must_be_decoded;
            if (skip_string_content(priv, &must_be_decoded)) {
                return 1;
            }
            priv->flags &= ~FLAG_IS_IN_STRING;
            continue;
        }
        if (!priv->len) {
            return 1;
        }
        switch (*priv->buf) {
            case '"': {
                priv->flags |= FLAG_IS_IN_STRING;
                break;
            }
            case '{':
            case '[': {
                if ((priv->flags & SKIP_MASK) == SKIP_MASK) {
                    return -1; /* Too many levels */
                }
                priv->flags += SKIP_ONE;
                break;
            }
            case '}':
            case ']': {
                priv->flags -= SKIP_ONE;
                break;
            }
            default: {
            }
        }
        next_char(priv);
    }
    return 0;
}

/* Skip the value of the announced element */
static int skip_value(tfsjson_string* priv) {
    int result;

    if (!(priv->flags & IS_SKIPPING)) {
        switch (*priv->buf) {
            case '{':
            case '[': {
                priv->flags += SKIP_ONE;
                next_char(priv);
                break;
            }
            case '"': {
                priv->flags |= FLAG_IS_IN_STRING;
                next_char(priv);
                break;
            }
            default: {
                tfsjson_string v;
                return tfsjson_value(priv, &v);
            }
        }
    }

    result = skip_content(priv);
    if (result) {
        return result;
    }
    priv->flags &= ~FLAG_IS_PENDING;
    priv->flags |= FLAG_NEED_COMMA;
    return 0;
}

int tfsjson_strcmp_charp(tfsjson_string a, const char* b) {
    /* Compare char per char and return the difference if chars are not equal */
    for (; a.len && *b; a.buf++, a.len--, b++) {
        int c = (unsigned char)*a.buf - (unsigned char)*b;
        if (c)
            return c;
    }

    if (*b)
        return -1; /* b is longer than a */
    return a.len ? 1 : 0; /* a is longer than b, or all equal */
}

int tfsjson_strncmp_charp(tfsjson_string a, const char* b, unsigned n) {
    for (; n && a.len && *b; a.buf++, a.len--, b++, n--) {
        int c = (unsigned char)*a.buf - (unsigned char)*b;
        if (c)
            return c;
    }

    if (!n)
        return 0;
    if (*b)
        return -1; /* b is longer than a */
    return a.len ? 1 : 0; /* a is longer than b, or all equal */
}

tfsjson_string tfsjson_strstr_charp(tfsjson_string a, const char* b) {
    /* Iterate string to be scanned */
    for (;; a.buf++, a.len--) {
        unsigned i = 0;
        /* Compare char per char */
        while (i < a.len && b[i] && a.buf[i] == b[i]) {
            i++;
        }
        if (!b[i]) {
            return a;
        }
        if (i == a.len) {
            break; /* The remaining content is too short */
        }
    }
    a.buf = NULL;
    a.len = 0;
    return a;
}

int tfsjson_init(tfsjson_string* priv, const void* buf, unsigned len, unsigned version) {
    static const char bom[] = "\xEF\xBB\xBF";
    unsigned i;

    if (version != 0) {
        return -1;
    }

    priv->buf = (const char*)buf;
    priv->len = len;
    priv->flags = 0;

    /* BOM detection */
    for (i = 0; i < 3 && i < len && priv->buf[i] == bom[i]; i++) {
    }
    if (i == 3) {
        priv->buf += 3;
        priv->len -= 3;
    }
    else if (i == len) {
        return 1;
    }

    /* Start detection */
    skip_spaces(priv);
    if (!priv->len) {
        return 1;
    }
    return type_from_char(*priv->buf) == TFSJSON_NONE ? -1 : 0;
}

int tfsjson_next(tfsjson_string* priv, tfsjson_string* n) {
    tfsjson_string priv_bak;
    tfsjson_type_t type;

    /* Skipping previous element, or finishing to leave the upper one, if needed */
    if (priv->flags & (FLAG_IS_PENDING | IS_SKIPPING)) {
        int result = (priv->flags & FLAG_IS_PENDING) ? skip_value(priv) : tfsjson_leave(priv);
        if (result) {
            return result;
        }
    }

    /* Only one root value */
    if (!(priv->flags & DEPTH_MASK) && (priv->flags & FLAG_NEED_COMMA)) {
        return -1;
    }

    skip_spaces(priv);
    if (!priv->len) {
        return 1;
    }

    /* Separator */
    if ((priv->flags & FLAG_NEED_COMMA) && *priv->buf == ',') {
        next_char(priv);
        priv->flags &= ~FLAG_NEED_COMMA;
        skip_spaces(priv);
        if (!priv->len) {
            return 1;
        }
    }
    priv_bak = *priv;

    /* End of the current level */
    if ((*priv->buf == '}' || *priv->buf == ']') && (priv->flags & DEPTH_MASK)) {
        next_char(priv);
        priv->flags -= DEPTH_ONE;
        priv->flags |= FLAG_NEED_COMMA;
        return -1;
    }

    if (priv->flags & FLAG_NEED_COMMA) {
        return -1; /* Malformed */
    }

    /* Name, it is a string followed by a colon */
    n->buf = NULL;
    n->len = 0;
    n->flags = 0;
    if (*priv->buf == '"' && (priv->flags & DEPTH_MASK)) {
        tfsjson_string start = *priv;
        tfsjson_string name;
        int result = get_string(priv, &name);
        if (!result) {
            skip_spaces(priv);
        }
        if (result || !priv->len) {
            *priv = priv_bak;
            return 1;
        }
        if (*priv->buf == ':') {
            next_char(priv);
            skip_spaces(priv);
            if (!priv->len) {
                *priv = priv_bak;
                return 1;
            }
            *n = name;
        }
        else {
            *priv = start; /* It is a value */
        }
    }

    /* Value */
    type = type_from_char(*priv->buf);
    if (type == TFSJSON_NONE) {
        *priv = priv_bak;
        return -1; /* Malformed */
    }
    n->flags |= (unsigned)type << TYPE_OFFSET;
    priv->flags |= FLAG_IS_PENDING;
    return 0;
}

int tfsjson_value(tfsjson_string* priv, tfsjson_string* v) {
    tfsjson_string priv_bak = *priv;
    tfsjson_type_t type;
    int result;

    /* Previous element must not be consumed, even partially */
    if (!(priv->flags & FLAG_IS_PENDING) || (priv->flags & IS_SKIPPING)) {
        return -1;
    }

    type = type_from_char(*priv->buf);
    switch (type) {
        case TFSJSON_OBJECT:
        case TFSJSON_ARRAY: {
            return -1; /* It must be entered, or skipped by the next call */
        }
        case TFSJSON_STRING: {
            result = get_string(priv, v);
            break;
        }
        default: {
            result = get_literal(priv, v);
        }
    }
    if (result) {
        *priv = priv_bak;
        return result;
    }

    v->flags |= (unsigned)type << TYPE_OFFSET;
    priv->flags &= ~FLAG_IS_PENDING;
    priv->flags |= FLAG_NEED_COMMA;
    return 0;
}

int tfsjson_enter(tfsjson_string* priv) {
    /* Previous element must not be consumed, even partially */
    if (!(priv->flags & FLAG_IS_PENDING) || (priv->flags & IS_SKIPPING)) {
        return -1;
    }

    if ((*priv->buf != '{' && *priv->buf != '[')
        || (priv->flags & DEPTH_MASK) == DEPTH_MASK) {
        return -1;
    }

    next_char(priv);
    priv->flags &= ~(FLAG_IS_PENDING | FLAG_NEED_COMMA);
    priv->flags += DEPTH_ONE;
    return 0;
}

int tfsjson_leave(tfsjson_string* priv) {
    int result;

    if (!(priv->flags & DEPTH_MASK)) {
        return -1; /* No entered element */
    }

    /* Start, else resuming. The value of an announced element is part of the content to skip */
    if ((priv->flags & FLAG_IS_PENDING) || !(priv->flags & IS_SKIPPING)) {
        if ((priv->flags & SKIP_MASK) == SKIP_MASK) {
            return -1; /* Too many levels */
        }
        priv->flags += SKIP_ONE;
        priv->flags &= ~FLAG_IS_PENDING;
    }
    result = skip_content(priv);
    if (result) {
        return result;
    }
    priv->flags -= DEPTH_ONE;
    priv->flags |= FLAG_NEED_COMMA;
    return 0;
}

tfsjson_type_t tfsjson_type(const tfsjson_string* v) {
    return (tfsjson_type_t)((v->flags >> TYPE_OFFSET) & 7);
}

/* Decode "\uXXXX", return -1 if it is not such sequence */
static long decode_u(const char* buf, unsigned len) {
    long value = 0;
    int i;

    if (len < 6 || buf[0] != '\\' || buf[1] != 'u') {
        return -1;
    }
    for (i = 2; i < 6; i++) {
        char c = buf[i];
        value <<= 4;
        if (c >= '0' && c <= '9')
            value |= c - '0';
        else if (c >= 'A' && c <= 'F')
            value |= c - ('A' - 10);
        else if (c >= 'a' && c <= 'f')
            value |= c - ('a' - 10);
        else
            return -1;
    }
    return value;
}

static unsigned encode_utf8(char* utf8, long value) {
    if (value < 0x0080) {
        utf8[0] = (char)value;
        return 1;
    }
    if (value < 0x0800) {
        utf8[0] = (char)(0xC0 | (value >> 6));
        utf8[1] = (char)(0x80 | (value & 0x3F));
        return 2;
    }
    if (value < 0x10000) {
        utf8[0] = (char)(0xE0 | (value >> 12));
        utf8[1] = (char)(0x80 | ((value >> 6) & 0x3F));
        utf8[2] = (char)(0x80 | (value & 0x3F));
        return 3;
    }
    utf8[0] = (char)(0xF0 | (value >> 18));
    utf8[1] = (char)(0x80 | ((value >> 12) & 0x3F));
    utf8[2] = (char)(0x80 | ((value >> 6) & 0x3F));
    utf8[3] = (char)(0x80 | (value & 0x3F));
    return 4;
}

void tfsjson_decode(void* s, const tfsjson_string* v, void (*func)(void*, const char*, unsigned)) {
    const char* buf = v->buf;
    const char* buf_begin = buf;
    unsigned len = v->len;

    if (!len) {
        return;
    }

    if (!(v->flags & FLAG_MUST_BE_DECODED)) {
        func(s, buf, len);
        return;
    }

    while (len) {
        char utf8[4];
        unsigned utf8_len = 1;
        unsigned escape_len = 2;

        if (*buf != '\\' || len < 2) {
            buf++;
            len--;
            continue;
        }

        switch (buf[1]) {
            case '"':
            case '\\':
            case '/': utf8[0] = buf[1]; break;
            case 'b': utf8[0] = '\b'; break;
            case 'f': utf8[0] = '\f'; break;
            case 'n': utf8[0] = '\n'; break;
            case 'r': utf8[0] = '\r'; break;
            case 't': utf8[0] = '\t'; break;
            default: {
                long value = decode_u(buf, len);
                if (value < 0) {
                    utf8_len = 0; /* Invalid, kept as is */
                    break;
                }
                escape_len = 6;
                if (value >= 0xD800 && value < 0xE000) {
                    /* Surrogates */
                    long low = value < 0xDC00 ? decode_u(buf + 6, len - 6) : -1;
                    if (low >= 0xDC00 && low < 0xE000) {
                        value = 0x10000 + ((value - 0xD800) << 10) + (low - 0xDC00);
                        escape_len = 12;
                    }
                    else {
                        value = 0xFFFD;
                    }
                }
                utf8_len = encode_utf8(utf8, value);
            }
        }

        if (utf8_len) {
            if (buf != buf_begin) {
                func(s, buf_begin, (unsigned)(buf - buf_begin));
            }
            func(s, utf8, utf8_len);
            buf_begin = buf + escape_len;
        }
        buf += escape_len;
        len -= escape_len;
    }
    if (buf != buf_begin) {
        func(s, buf_begin, (unsigned)(buf - buf_begin));
    }
}

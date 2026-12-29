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
 * Walk of a JSON content with the tfsjson API, with a text trace of the results
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest.h"
#include "tfsjson/tfsjson.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Deepest level entered by the walks (deeper content is skipped by the parser) */
#define WALK_DEPTH_MAX 32

static const char* const type_names[] = {
    "none",
    "object",
    "array",
    "string",
    "number",
    "boolean",
    "null"
};

static void* check_alloc(void* p) {
    if (!p) {
        fputs("Out of memory\n", stderr);
        abort();
    }
    return p;
}

/** -------------------------------------------------------------------------
        Walker
------------------------------------------------------------------------- **/

typedef struct walker {
    /* Input */
    const unsigned char*    data;
    size_t                  size;
    const walk_config* config;

    /* Current buffer, exact size of what the parser can read */
    unsigned char*          buffer;
    size_t                  buffer_size;
    size_t                  exposed;   /* count of bytes of data already provided */
    unsigned                chunk_rng;

    /* Parser */
    tfsjson_parser          p;
    int                     is_init;

    /* Walk */
    unsigned                rng;
    int                     depth;
    unsigned long           calls;
    int                     stop;      /* 1 = no more data, 2 = harness check failed */
    trace*             out;
} walker;

enum call_type {
    call_next,
    call_value,
    call_enter,
    call_leave,
    call_max
};
static const char* const call_names[call_max] = {
    "next",
    "value",
    "enter",
    "leave"
};

/* xorshift32 */
static unsigned rng_next(unsigned* state) {
    unsigned long x = *state;
    if (!x) {
        x = 0x9E3779B9UL;
    }
    x ^= (x << 13) & 0xFFFFFFFFUL;
    x ^= x >> 17;
    x ^= (x << 5) & 0xFFFFFFFFUL;
    *state = (unsigned)x;
    return (unsigned)x;
}

static void put_escaped(walker* w, const char* buf, size_t len) {
    size_t i;
    trace_puts(w->out, "\"");
    for (i = 0; i < len; i++) {
        const unsigned char c = (unsigned char)buf[i];
        char tmp[8];
        switch (c) {
            case '"':  trace_puts(w->out, "\\\""); break;
            case '\\': trace_puts(w->out, "\\\\"); break;
            case '\n': trace_puts(w->out, "\\n"); break;
            case '\r': trace_puts(w->out, "\\r"); break;
            case '\t': trace_puts(w->out, "\\t"); break;
            default:
                snprintf(tmp, sizeof(tmp), c >= 0x20 && c < 0x7F ? "%c" : "\\x%02X", c);
                trace_puts(w->out, tmp);
        }
    }
    trace_puts(w->out, "\"");
}

static void error(walker* w, const char* call, const char* message) {
    trace_puts(w->out, "ERROR: ");
    trace_puts(w->out, call);
    trace_puts(w->out, ": ");
    trace_puts(w->out, message);
    trace_puts(w->out, "\n");
    w->stop = 2;
}

static void decode_append(void* s, const char* buf, unsigned len) {
    trace_append((trace*)s, buf, len);
}

static void put_string(walker* w, const tfsjson_string* s) {
    trace decoded;
    if (!s->buf) {
        trace_puts(w->out, " -"); /* No name */
        return;
    }
    trace_init(&decoded);
    trace_puts(w->out, " ");
    put_escaped(w, s->buf, s->len);
    tfsjson_decode(&decoded, s, decode_append);
    if (decoded.len > s->len) {
        error(w, "decode", "decoded content is longer than the encoded content");
    }
    else if (decoded.len != s->len || (decoded.len && memcmp(decoded.buf, s->buf, decoded.len))) {
        trace_puts(w->out, " -> ");
        put_escaped(w, decoded.buf, decoded.len);
    }
    trace_free(&decoded);
}

/* Count of bytes of data consumed by the parser */
static unsigned long consumed(const walker* w) {
    return w->is_init ? (unsigned long)(w->exposed - w->p.len) : 0;
}

/* Check that the parser is still in the buffer, with the end of the buffer as end */
static int check(walker* w, const char* name) {
    const size_t begin = (size_t)w->buffer;
    const size_t pos = (size_t)w->p.buf;
    if (pos < begin || pos - begin > w->buffer_size || pos - begin + w->p.len != w->buffer_size) {
        error(w, name, "parser position is out of the buffer");
        return 1;
    }
    if (++w->calls > 64 + 16 * (unsigned long)w->size) {
        error(w, name, "too many calls, the parser does not progress");
        return 1;
    }
    return 0;
}

/* New buffer with the bytes not consumed by the parser and the next chunk, return 0 if no more data */
static int refill(walker* w) {
    const size_t remain = w->size - w->exposed;
    const size_t keep = w->is_init ? w->p.len : w->exposed;
    size_t add = w->config->chunk;
    unsigned char* buffer;
    if (!remain) {
        return 0;
    }
    if (add && w->config->chunk_seed) {
        add = 1 + rng_next(&w->chunk_rng) % add;
    }
    if (!add || add > remain) {
        add = remain;
    }
    buffer = (unsigned char*)check_alloc(malloc(keep + add));
    memcpy(buffer, w->is_init ? (const unsigned char*)w->p.buf : w->data, keep);
    memcpy(buffer + keep, w->data + w->exposed, add);
    free(w->buffer);
    w->buffer = buffer;
    w->buffer_size = keep + add;
    w->exposed += add;
    if (w->is_init) {
        w->p.buf = (const char*)buffer;
        w->p.len = (unsigned)w->buffer_size;
    }
    return 1;
}

static int call_api(walker* w, int type, tfsjson_string* s) {
    switch (type) {
        case call_next:  return tfsjson_next(&w->p, s);
        case call_value: return tfsjson_value(&w->p, s);
        case call_enter: return tfsjson_enter(&w->p);
        default:         return tfsjson_leave(&w->p);
    }
}

/* Call with new buffers while the parser needs more data and data is available, and trace of the result */
static int call(walker* w, int type, tfsjson_string* s) {
    char tmp[64];
    int result, i;
    memset(s, 0, sizeof(*s));
    do {
        result = call_api(w, type, s);
        if (check(w, call_names[type])) {
            return 2;
        }
    } while (result == 1 && refill(w));

    for (i = 0; i < w->depth; i++) {
        trace_puts(w->out, "  ");
    }
    snprintf(tmp, sizeof(tmp), "%s %d", call_names[type], result);
    trace_puts(w->out, tmp);
    if (!result && (type == call_next || type == call_value)) {
        trace_puts(w->out, " ");
        trace_puts(w->out, type_names[tfsjson_type(s)]);
        put_string(w, s);
    }
    else if (result < 0 && type == call_next && s->buf) {
        put_string(w, s); /* Closing bracket */
    }
    snprintf(tmp, sizeof(tmp), " @%lu\n", consumed(w));
    trace_puts(w->out, tmp);
    if (result > 0 && !w->stop) {
        w->stop = 1;
    }
    return result;
}

static int walk_level(walker* w, int max);

/* Return 0 if the element is entered (its content is parsed, or left if max is not -1) */
static int do_enter(walker* w, int max) {
    tfsjson_string unused;
    int ended;
    if (w->depth >= WALK_DEPTH_MAX) {
        return -1; /* Content is skipped by the next call */
    }
    if (call(w, call_enter, &unused)) {
        return -1;
    }
    w->depth++;
    ended = walk_level(w, max);
    w->depth--;
    if (!ended && !w->stop && max >= 0) {
        call(w, call_leave, &unused);
    }
    return 0;
}

/* Return 1 if the current level was left */
static int handle_random(walker* w) {
    tfsjson_string v;
    switch (rng_next(&w->rng) % 8) {
        case 0: /* Skipped by the next call */
            break;
        case 1: /* Some elements then leave */
            do_enter(w, (int)(rng_next(&w->rng) % 3));
            break;
        case 2: /* Leave the current level, or -1 if it is the root */
            return !call(w, call_leave, &v);
        case 3: /* No more value after the value */
            call(w, call_value, &v);
            if (!w->stop) {
                call(w, call_value, &v);
            }
            break;
        case 4: /* Enter after value */
            call(w, call_value, &v);
            if (!w->stop) {
                do_enter(w, -1);
            }
            break;
        default: /* Enter, or value if it is not possible */
            if (do_enter(w, -1) && !w->stop) {
                call(w, call_value, &v);
            }
    }
    return 0;
}

/* Return 1 if the end of the level was reached or if the level was left */
static int walk_level(walker* w, int max) {
    int count;
    for (count = 0; max < 0 || count < max; count++) {
        tfsjson_string s;
        int is_container;
        if (call(w, call_next, &s)) {
            return !w->stop;
        }
        is_container = tfsjson_type(&s) == TFSJSON_OBJECT || tfsjson_type(&s) == TFSJSON_ARRAY;
        switch (w->config->mode) {
            default:
                if (is_container) {
                    do_enter(w, -1);
                }
                else {
                    call(w, call_value, &s);
                }
                break;
            case walk_value:
            case walk_skip:
                if (!w->depth && is_container) {
                    do_enter(w, -1);
                }
                else if (w->config->mode == walk_value) {
                    call(w, call_value, &s);
                }
                break;
            case walk_random:
                if (handle_random(w)) {
                    return 1;
                }
        }
        if (w->stop) {
            return 0;
        }
    }
    return 0;
}

/* First buffer and parser init, with more data if needed */
static int walk_init(walker* w, const unsigned char* data, size_t size, const walk_config* config, trace* out) {
    int result;
    memset(w, 0, sizeof(*w));
    w->data = data;
    w->size = size;
    w->config = config;
    w->out = out;
    w->rng = config->seed;
    w->chunk_rng = config->chunk_seed;
    w->exposed = config->first && config->first < size ? config->first : size;
    w->buffer = (unsigned char*)check_alloc(malloc(w->exposed ? w->exposed : 1));
    memcpy(w->buffer, data, w->exposed);
    w->buffer_size = w->exposed;
    do {
        result = tfsjson_init(&w->p, w->buffer, (unsigned)w->buffer_size, 0);
    } while (result == 1 && refill(w));
    if (!result) {
        w->is_init = 1;
        check(w, "init");
    }
    return result;
}

int json_walk(const unsigned char* data, size_t size, const walk_config* config, trace* out) {
    walker w;
    char tmp[64];
    const int result = walk_init(&w, data, size, config, out);
    snprintf(tmp, sizeof(tmp), "init %d\n", result);
    trace_puts(out, tmp);
    if (!result && !w.stop) {
        walk_level(&w, -1);
    }
    if (w.stop != 2) {
        snprintf(tmp, sizeof(tmp), "end %lu\n", (unsigned long)size - consumed(&w));
        trace_puts(out, tmp);
    }
    free(w.buffer);
    return w.stop == 2;
}

/** -------------------------------------------------------------------------
        Chaos walker
------------------------------------------------------------------------- **/

int json_walk_chaos(const unsigned char* data, size_t size, unsigned seed, trace* out) {
    walk_config config;
    walker w;
    memset(&config, 0, sizeof(config));
    config.seed = seed;
    config.first = 1 + seed % 16;
    config.chunk = 1 + (seed >> 4) % 64;
    config.chunk_seed = seed | 1;
    if (!walk_init(&w, data, size, &config, out) && !w.stop) {
        const unsigned long count = 64 + 4 * (unsigned long)size;
        unsigned long i;
        for (i = 0; i < count && !w.stop; i++) {
            const unsigned x = rng_next(&w.rng);
            const int type = (int)((x >> 3) % call_max);
            tfsjson_string s;
            int result;
            if (!(x & 7)) {
                refill(&w); /* Even if the parser does not need more data */
                continue;
            }
            memset(&s, 0xA5, sizeof(s)); /* Garbage, the parser must not rely on it */
            result = call_api(&w, type, &s);
            w.calls = 0; /* Calls without progress are expected */
            if (check(&w, call_names[type])) {
                break;
            }
            if (!result && (type == call_next || type == call_value)) {
                put_string(&w, &s); /* All bytes are read */
                w.rng += (unsigned)tfsjson_strcmp_charp(s, "a");
            }
            else if (result < 0 && type == call_next) {
                put_string(&w, &s);
            }
            else if (result > 0) {
                refill(&w);
            }
        }
    }
    free(w.buffer);
    return w.stop == 2;
}

/** -------------------------------------------------------------------------
        Walk with tfsjson_feed and tfsjson_finish
------------------------------------------------------------------------- **/

typedef struct finish_walker {
    const unsigned char* data;
    size_t               size;
    size_t               exposed; /* count of bytes of data already provided */
    unsigned             rng;     /* 0 if all data is provided at once */
    int                  is_finished;
    unsigned char*       buffer;
    tfsjson_parser        p;
} finish_walker;

/* New buffer of the exact size of what the parser can read, with the len bytes at begin and more data */
static unsigned char* finish_more(finish_walker* w, const char* begin, size_t len, size_t* new_len) {
    size_t more = w->size - w->exposed;
    unsigned char* buffer;
    if (w->rng) {
        const size_t max = w->size <= 16384 ? 16 : 65536;
        w->rng = w->rng * 1103515245u + 12345u;
        if (!w->rng) {
            w->rng = 1;
        }
        if (more > 1 + (w->rng >> 8) % max) {
            more = 1 + (w->rng >> 8) % max;
        }
    }
    buffer = (unsigned char*)check_alloc(malloc(len + more ? len + more : 1));
    if (len) {
        memcpy(buffer, begin, len);
    }
    if (more) {
        memcpy(buffer + len, w->data + w->exposed, more);
    }
    w->exposed += more;
    *new_len = len + more;
    return buffer;
}

/* Same call again until more data is not needed or not available, return the result of the call */
static int finish_call(finish_walker* w, int type, tfsjson_string* a) {
    int is_complete = 0;
    for (;;) {
        int result;
        switch (type) {
            case call_next:  result = tfsjson_next(&w->p, a); break;
            case call_value: result = tfsjson_value(&w->p, a); break;
            case call_enter: result = tfsjson_enter(&w->p); break;
            default:         result = tfsjson_leave(&w->p);
        }
        if (is_complete && (result == TFSJSON_MORE || (type == call_next && result != TFSJSON_END))) {
            return -100; /* tfsjson_finish indicated that there is nothing more */
        }
        if (result != TFSJSON_MORE) {
            return result;
        }
        if (w->exposed < w->size) {
            size_t len;
            unsigned char* buffer = finish_more(w, w->p.buf, w->p.len, &len);
            if (tfsjson_feed(&w->p, buffer, (unsigned)len)) {
                return -101;
            }
            free(w->buffer);
            w->buffer = buffer;
        }
        else if (!w->is_finished) {
            w->is_finished = 1;
            is_complete = !tfsjson_finish(&w->p);
        }
        else {
            return result;
        }
    }
}

static void finish_put(trace* out, const char* name, int result, const tfsjson_string* s) {
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "%s %d ", name, result);
    trace_puts(out, tmp);
    if (s && s->buf) {
        char* decoded = (char*)check_alloc(malloc((size_t)s->len + 1));
        const unsigned len = tfsjson_decode_buffer(decoded, s->len + 1, s);
        trace_append(out, s->buf, s->len);
        trace_puts(out, " -> ");
        trace_append(out, decoded, len <= s->len ? len : 0);
        snprintf(tmp, sizeof(tmp), " type %d equal %d", (int)tfsjson_type(s), tfsjson_equal(*s, decoded));
        trace_puts(out, tmp);
        free(decoded);
    }
    trace_puts(out, "\n");
}

int json_walk_finish(const unsigned char* data, size_t size, unsigned chunk_seed, trace* out) {
    finish_walker w;
    tfsjson_string a;
    unsigned depth = 0;
    unsigned long i;
    int result;
    size_t len = 0;
    memset(&w, 0, sizeof(w));
    w.data = data;
    w.size = size;
    w.rng = chunk_seed;
    do {
        unsigned char* buffer = finish_more(&w, (const char*)w.buffer, len, &len);
        free(w.buffer);
        w.buffer = buffer;
        result = tfsjson_init(&w.p, buffer, (unsigned)len, 0);
    } while (result == TFSJSON_MORE && w.exposed < size);
    finish_put(out, "init", result, NULL);
    if (result) {
        free(w.buffer);
        return 0;
    }
    if (!chunk_seed) {
        w.is_finished = 1;
        tfsjson_finish(&w.p);
    }

    /* The calls depend only on what was already provided, so they are the same whatever are the chunks */
    for (i = 0; result != TFSJSON_MORE && result > -100; i++) {
        const unsigned x = (unsigned)(i * 2654435761UL >> 7);
        result = finish_call(&w, call_next, &a);
        finish_put(out, "next", result, result <= 0 ? &a : NULL);
        if (result == TFSJSON_END) {
            if (!a.buf && !depth) {
                break;
            }
            if (!a.buf) {
                result = finish_call(&w, call_leave, &a); /* Refused content */
                finish_put(out, "leave", result, NULL);
            }
            depth -= depth ? 1 : 0;
        }
        if (result) {
            continue;
        }
        switch (x % 8) {
            case 0:
                break;
            case 1:
                if (depth) {
                    result = finish_call(&w, call_leave, &a);
                    finish_put(out, "leave", result, NULL);
                    depth--;
                }
                break;
            case 2:
            case 3:
                result = finish_call(&w, call_value, &a);
                finish_put(out, "value", result, result ? NULL : &a);
                break;
            default:
                result = finish_call(&w, call_enter, &a);
                finish_put(out, "enter", result, NULL);
                depth += result ? 0 : 1;
        }
    }
    finish_put(out, "finish", tfsjson_finish(&w.p), NULL);
    free(w.buffer);
    return result <= -100;
}

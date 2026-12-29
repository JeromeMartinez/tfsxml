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
 * Example: outline of a JSON file loaded in memory
 *
 * Usage: HowToUse_Json file.json
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "tfsjson/tfsjson.h"
#include <stdio.h>
#include <stdlib.h>

static void print_append(void* s, const char* buf, unsigned len) {
    fwrite(buf, 1, len, (FILE*)s);
}

/* Return 1 if the content is truncated */
static int parse_level(tfsjson_parser* p, int depth) {
    tfsjson_string n, v;
    int result, i;

    /* Members of an object, items of an array, or the root value */
    while (!(result = tfsjson_next(p, &n))) {
        for (i = 0; i < depth; i++) {
            fputs("  ", stdout);
        }
        if (n.buf) {
            tfsjson_decode(stdout, &n, print_append);
            fputs(": ", stdout);
        }
        switch (tfsjson_type(&n)) {
            case TFSJSON_OBJECT:
            case TFSJSON_ARRAY:
                puts(tfsjson_type(&n) == TFSJSON_OBJECT ? "{}" : "[]");
                /* If it is not possible to enter (too many levels), the content is skipped by the next call */
                if (!tfsjson_enter(p) && parse_level(p, depth + 1)) {
                    return 1;
                }
                break;
            default:
                result = tfsjson_value(p, &v);
                if (result) {
                    putchar('\n');
                    return result == TFSJSON_MORE;
                }
                tfsjson_decode(stdout, &v, print_append);
                putchar('\n');
        }
    }

    /* TFSJSON_END at the end of the level (n is then the closing bracket), more data is not available */
    return result == TFSJSON_MORE;
}

int main(int argc, char* argv[]) {
    FILE* f;
    char* buf;
    long size;
    tfsjson_parser p;
    int truncated;

    if (argc != 2) {
        fputs("Usage: HowToUse_Json file.json\n", stderr);
        return 1;
    }

    /* Whole file in memory */
    f = fopen(argv[1], "rb");
    if (!f || fseek(f, 0, SEEK_END) || (size = ftell(f)) < 0 || fseek(f, 0, SEEK_SET)) {
        fprintf(stderr, "%s can not be read\n", argv[1]);
        return 1;
    }
    buf = (char*)malloc(size ? (size_t)size : 1);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) {
        fprintf(stderr, "%s can not be read\n", argv[1]);
        free(buf);
        fclose(f);
        return 1;
    }
    fclose(f);

    if (tfsjson_init(&p, buf, (unsigned)size, 0)) {
        fprintf(stderr, "%s is not JSON\n", argv[1]);
        free(buf);
        return 1;
    }
    tfsjson_finish(&p); /* The whole content is in the buffer */
    truncated = parse_level(&p, 0);
    if (truncated) {
        fprintf(stderr, "%s is truncated\n", argv[1]);
    }

    free(buf);
    return truncated;
}

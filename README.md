# tfsxml

Tiny Fast Streamable XML parser

- **Tiny**: 1 C file and 1 header (with a [C++ interface](#c) too), C89, no allocation, no dependency
  (`memchr()` from the C library is used for speed, `TFSXML_NO_LIBC` removes it, `TFSXML_NO_WORD`
  removes the search by blocks of 8 to 64 bytes, `TFSXML_NO_SSE2` removes only SSE2 and AVX2,
  `TFSXML_NO_NEON` removes only NEON, `TFSXML_NO_AVX2` removes only AVX2, which is used for long content if the processor has it)
- **Fast**: no copy, no tree, the content is decoded only on request,
  long content is scanned by blocks of up to 64 bytes
- **Streamable**: the content can be provided in several chunks, the parser
  says when it needs more data and resumes where it stopped

Used by [MediaInfoLib](https://github.com/MediaArea/MediaInfoLib) for ADM,
XMP and other XML based metadata.

A [compatibility layer with the tinyxml2 API](Source/Doc/TinyXml2.md)
(C++, read-only DOM, same results as tinyxml2 6.2.0) is also provided.

A [JSON parser](#json) with the same principles, tfsjson, is also provided.

## Usage

```c
#include "tfsxml/tfsxml.h"

/* <library><book id="1"><title>Notes on Clocks</title></book></library> */
tfsxml_parser p;
tfsxml_string n, v;
if (tfsxml_init(&p, buf, len, 0))
    return; /* Not XML */
tfsxml_finish(&p); /* The whole content is in the buffer */
while (!tfsxml_next(&p, &n)) {                        /* Elements of the first level */
    if (tfsxml_equal(n, "library") && !tfsxml_enter(&p)) {
        while (!tfsxml_next(&p, &n)) {                /* Elements of the second level */
            if (!tfsxml_equal(n, "book"))
                continue;                             /* Content is skipped */
            while (!tfsxml_attr(&p, &n, &v)) {}       /* Attributes */
            if (!tfsxml_enter(&p)) {
                while (!tfsxml_next(&p, &n)) {        /* Elements of the third level */
                    if (tfsxml_equal(n, "title") && !tfsxml_value(&p, &v))
                        tfsxml_decode(out, &v, append); /* Entities and CDATA decoded */
                }
            }
        }
    }
}
```

Return values of the functions: `TFSXML_OK` (`0`), `TFSXML_END` (`-1`) = nothing
(more) at this level, `TFSXML_MORE` (`1`) = need of more data. After
`tfsxml_finish()`, `TFSXML_MORE` means that the content is truncated.

`tfsxml_next()` also returns processing instructions (`?target data?`), comments
(`!-- text --`) and other declarations (`!DOCTYPE ...`), and the name in the
end tag when it returns `-1` at the end of an element. `tfsxml_type()`
indicates which one it is. `tfsxml_value()`
returns the content until the first sub-element, comment or processing
instruction, the next call skips the rest of the element. `tfsxml_text()` returns the
text before the next element or markup (mixed content, e.g. `<p>a <b>b</b> c</p>`).

`tfsxml_decode()` provides the decoded content to a function,
`tfsxml_decode_buffer()` writes it in a buffer (`v.len + 1` bytes are always
enough, it is a bit faster with `v.len + 64` bytes). `tfsxml_to_int64()`,
`tfsxml_to_uint64()`, `tfsxml_to_double()` and `tfsxml_to_bool()` convert a
value without copy and whatever is the locale, they return `-1` if it is not
possible.

Strings are compared with `tfsxml_equal()` (decoded content),
`tfsxml_strcmp_charp()`, `tfsxml_strncmp_charp()` and
`tfsxml_strstr_charp()`. For names with a namespace prefix,
`tfsxml_strcmp_local_charp()` compares the local name (`dc:title` and `title`
match `"title"`), `tfsxml_strcmp_prefix_charp()` compares the prefix
(`dc:title` matches `"dc"`, `title` matches `""`), `tfsxml_local_name()` and
`tfsxml_prefix()` return these parts.

See [HowToUse.c](Source/Example/HowToUse.c) for a complete example.

## Streaming

When a function returns `1`, `p.buf` and `p.len` are the part of the buffer not
yet consumed by the parser. Provide a buffer starting with this part followed by
more data with `tfsxml_feed(&p, buf, len)`, and call the same function again.
Strings returned before point to the previous buffer. When there is no more data,
call `tfsxml_finish(&p)`: if it returns `0` the whole content is parsed, else call
the same function again, it returns `1` only if the content is truncated.

See [HowToUse_Stream.c](Source/Example/HowToUse_Stream.c) for a complete example.

## C++

With C++11 or later, `tfsxml.h` and `tfsjson.h` also provide the parsers as
loops, without tree in memory. What is not read is skipped:

```cpp
#include "tfsxml/tfsxml.h"

tfsxml::document doc(buf, len);
for (auto library : doc) {
    for (auto book : library) {
        if (book.name() != "book")
            continue;
        for (auto a : book.attributes())
            if (a.name == "id")
                id = a.value.get<int>();
        for (auto field : book)
            if (field.name() == "title")
                title = field.value().str();
    }
}
if (!doc.is_complete()) {
    // Truncated
}
```

An element can be used only until the next one is requested, and the buffer must
be kept during the parsing. The whole content must be in the buffer.

`str()` creates a `std::string`. `view()` is faster: it provides a `std::string_view`
on the content, without copy. Only a content having something to decode (`A &amp; B`)
is decoded, in the buffer provided by the caller, which can be used again for the next one:

```cpp
tfsxml::buffer decoded; // Or a std::string, slower because it is filled with zeros before the decoding
...
            if (field.name() == "title")
                print(field.value().view(decoded)); // Can be used until decoded is modified
```

Before C++17, the type is `tfsxml::string_view`, a small class with the main functions of
`std::string_view`. Any other type is possible if it is constructed from a pointer and a
size: `view<QByteArrayView>(decoded)`. `raw()` provides the content without decoding.

In C, `flags & TFSXML_ENCODED` (or `TFSJSON_ENCODED`) indicates if the content must be decoded,
else `buf` and `len` can be used directly.

## JSON

`tfsjson` (`Source/tfsjson/tfsjson.c` and `Source/tfsjson/tfsjson.h`, no
dependency) has the same usage as tfsxml, with the same return values and the
same way to provide the content in several chunks:

```c
#include "tfsjson/tfsjson.h"

/* {"books":[{"id":1,"title":"Notes on Clocks"}]} */
tfsjson_parser p;
tfsjson_string n, v;
if (tfsjson_init(&p, buf, len, 0))
    return; /* Not JSON */
tfsjson_finish(&p); /* The whole content is in the buffer */
if (tfsjson_next(&p, &n) || tfsjson_enter(&p))            /* Root value */
    return;
while (!tfsjson_next(&p, &n)) {                           /* Members of the root object */
    if (!tfsjson_equal(n, "books") || tfsjson_enter(&p))
        continue;                                         /* Content is skipped */
    while (!tfsjson_next(&p, &n)) {                       /* Items of the array, without name */
        if (tfsjson_enter(&p))
            continue;
        while (!tfsjson_next(&p, &n)) {                   /* Members of the item */
            if (tfsjson_equal(n, "title") && !tfsjson_value(&p, &v))
                tfsjson_decode(out, &v, append);          /* Escape sequences decoded */
        }
    }
}
```

`tfsjson_type()` gives the type of an element (object, array, string, number,
boolean, null) from its name or its value. An object or an array has no value,
it is entered or skipped. Numbers are provided as text, `tfsjson_to_int64()`,
`tfsjson_to_uint64()` and `tfsjson_to_double()` convert them.

It is not a validator: malformed content is parsed as much as possible, without
crash or hang. A closing bracket always closes the current level, even if it is
not the expected one (`b` is read in `{"a":[1},"b":2}`) or if it is after a
comma (`[1,]`). A member of an object without name or without value (`{1}`,
`{"a"}`) is provided as a value without name, as an item of an array. In entered
elements, other errors are refused: missing comma (`[1 2]`), missing value
(`{"a":}`, `[1,,2]`), name in an array (`["a":1]`), incorrect literal. Skipped
content is not checked. `TFSJSON_NO_WORD` removes the search by blocks of 8 to 64
bytes, `TFSJSON_NO_SSE2` removes only SSE2 and AVX2, `TFSJSON_NO_NEON` removes
only NEON, `TFSJSON_NO_AVX2` removes only AVX2 (used if the processor has it),
`TFSJSON_NO_LIBC` removes the use of the C library
(`memchr()` and `strtod()`).

When content is refused, functions return -1 and the parser no longer advances:
what was already provided is valid, the loops of the caller end as at the end of
the element, but the string filled by `tfsjson_next()` has a `buf` which is
`NULL`, instead of the closing bracket (`}` or `]`).
`tfsjson_leave()` skips the end of the refused element, for continuing with the
following ones.

As with tfsxml, what follows the root value is parsed: content with one JSON
value per line is supported, and 1 (more data is needed) is returned after the
last one, or -1 if `tfsjson_finish()` was called. `tfsjson_finish()` is also
needed for a content which is only a number, its end is not known without it.

At most 1023 levels can be entered: `tfsjson_enter()` returns -1 for the next
one, it is then skipped as any not entered element. A skip is limited to 2^23 - 1
levels, deeper content is refused.

See [HowToUse_Json.c](Source/Example/HowToUse_Json.c) for a complete example.

## Limitations

tfsxml is not a validating parser:
- UTF-8 (or ASCII compatible) content only, a UTF-16 content is rejected
- no DTD processing (a DOCTYPE with its internal subset is provided as a whole), no custom entities
- names are not decoded, namespaces are not processed (prefixes are not
  resolved to namespace URIs, they can only be compared)
- end tags are counted, not matched with start tags (the name in the end tag
  is provided for checking it)
- malformed content is parsed as much as possible, without crash or hang
- at most 1023 levels can be entered, deeper elements are skipped

## Build

CMake:
```sh
cmake -S Project/CMake -B Build -DCMAKE_BUILD_TYPE=Release
cmake --build Build --config Release
ctest --test-dir Build -C Release
```

GNU autotools:
```sh
cd Project/GNU/Library
./autogen.sh
./configure
make
make check
```

Visual Studio: `Project/MSVC2026/tfsxml.slnx` (Visual Studio 2026) or
`Project/MSVC2022/tfsxml.sln` (Visual Studio 2022)

WebAssembly with Emscripten, `-msimd128` permits the use of the SIMD instructions:
```sh
emcmake cmake -S Project/CMake -B Build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-msimd128 -DCMAKE_CXX_FLAGS=-msimd128
cmake --build Build
```

The library can also be used by adding `Source/tfsxml/tfsxml.c` and
`Source/tfsxml/tfsxml.h` (or the same files of `Source/tfsjson`) to a project.

### Migration from version 0.1

The parser has its own type: `tfsxml_string p` used with `tfsxml_init()` must be
replaced by `tfsxml_parser p`. It is an error with a C++ compiler and with recent C
compilers, but only a warning with older C compilers: it must be fixed, as
`tfsxml_parser` is bigger. `tfsxml_init()` returns `1` instead of `-1` if the
buffer has only a BOM and whitespaces. `tfsxml_enter()` returns `-1` after 1023
entered levels. Other functions are the same.

The tinyxml2 compatibility layer (`tfsxml_tinyxml2` library, C++11) is built
by default, `-DTFSXML_BUILD_TINYXML2=OFF` (CMake) or `--disable-tinyxml2`
(GNU autotools) disable it.

## Tests

The regression test tool checks the API, the expected traces of the test files,
and that the results do not depend on how the content is split in chunks. A
fuzzer is also available. The tinyxml2 compatibility layer has its own expected
results, and can be compared with tinyxml2.

The test files are in the
[tfsxml-RegressionTestingFiles](https://github.com/MediaArea/tfsxml-RegressionTestingFiles)
repository. The CMake and GNU autotools builds look for it next to the tfsxml
directory, without it only the API unit tests are run:
```sh
git clone https://github.com/MediaArea/tfsxml-RegressionTestingFiles.git ../tfsxml-RegressionTestingFiles
```

See the [regression test protocol](Source/Doc/RegressionTest.md).

## Benchmark

```sh
make -C Source/Bench bench         # tfsxml and tfsjson only
make -C Source/Bench bench-others  # download, build and compare other libraries, and test their behavior
```

Speed in GB of content per second, higher is better. One thread, best of several runs. tfsxml
and tfsjson are first, then the other libraries from the fastest to the slowest one with the
mixed content of 100 KB. All the libraries must provide the same content, this is checked.

- x86-64: virtual machine with an Intel Xeon at 2.6 GHz, GCC 13.3 with `-O2`
- ARM64: Neoverse-N2 (machine of GitHub Actions), GCC 15.2 with `-O2`
- WebAssembly: Emscripten 4.0.9 with `-O2 -msimd128 -msse2`, Node.js 26, same machine as x86-64

### Speed with XML

x86-64:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Attributes | Small elements | Find | Memory, long texts | Memory, attributes | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsxml, C** | 1.11 | 1.33 | 1.23 | 1.19 | 8.07 | 1.03 | 0.44 | 3.13 | 0 | 0 | 19 KB |
| **tfsxml, C++** | 1.14 | 1.42 | 1.32 | 1.25 | 8.16 | 0.94 | 0.51 | 3.21 | 0 | 0 | 20 KB |
| **tfsxml, tinyxml2 layer** | 0.29 | 0.38 | 0.32 | 0.24 | 2.17 | 0.23 | 0.13 | 0.51 | 1.3 x | 7.2 x | 37 KB |
| pugixml, in place | 0.51 | 0.55 | 0.49 | 0.37 | 2.12 | 0.39 | 0.21 | 0.87 | 0.1 x | 3.8 x | 29 KB |
| pugixml | 0.49 | 0.54 | 0.46 | 0.33 | 2.02 | 0.38 | 0.21 | 0.78 | 1.1 x | 4.8 x | 29 KB |
| tinyxml2 | 0.14 | 0.15 | 0.12 | 0.11 | 0.48 | 0.13 | 0.06 | 0.15 | 1.3 x | 8.5 x | 41 KB |
| expat | 0.08 | 0.14 | 0.14 | 0.14 | 0.29 | 0.09 | 0.08 | 0.14 | 0 | 0 | 158 KB |
| libxml2 | 0.05 | 0.07 | 0.06 | 0.08 | 0.21 | 0.04 | 0.04 | 0.06 | 1.9 x | 20.9 x | 216 KB |

ARM64:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Attributes | Small elements | Find | Memory, long texts | Memory, attributes | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsxml, C** | 1.16 | 1.39 | 1.40 | 1.40 | 6.94 | 1.15 | 0.45 | 3.68 | 0 | 0 | 17 KB |
| **tfsxml, C++** | 1.19 | 1.48 | 1.49 | 1.49 | 7.09 | 1.08 | 0.52 | 3.69 | 0 | 0 | 18 KB |
| **tfsxml, tinyxml2 layer** | 0.34 | 0.42 | 0.42 | 0.39 | 2.18 | 0.28 | 0.15 | 0.64 | 1.3 x | 7.2 x | 36 KB |
| pugixml, in place | 0.69 | 0.75 | 0.75 | 0.71 | 2.72 | 0.41 | 0.27 | 1.29 | 0.1 x | 3.8 x | 28 KB |
| pugixml | 0.66 | 0.74 | 0.73 | 0.67 | 2.59 | 0.41 | 0.27 | 1.24 | 1.1 x | 4.8 x | 28 KB |
| tinyxml2 | 0.17 | 0.17 | 0.17 | 0.16 | 0.53 | 0.15 | 0.06 | 0.21 | 1.3 x | 8.5 x | 41 KB |
| expat | 0.11 | 0.15 | 0.15 | 0.15 | 0.32 | 0.09 | 0.08 | 0.16 | 0 | 0 | 144 KB |
| libxml2 | 0.08 | 0.09 | 0.10 | 0.10 | 0.24 | 0.05 | 0.04 | 0.10 | 1.9 x | 20.9 x | 224 KB |

WebAssembly:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Attributes | Small elements | Find | Memory, long texts | Memory, attributes | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsxml, C** | 0.73 | 0.84 | 0.79 | 0.80 | 5.72 | 0.47 | 0.26 | 2.48 | 0 | 0 | 15 KB |
| **tfsxml, C++** | 0.79 | 0.94 | 0.88 | 0.83 | 5.68 | 0.48 | 0.31 | 2.48 | 0 | 0 | 17 KB |
| **tfsxml, tinyxml2 layer** | 0.20 | 0.25 | 0.23 | 0.23 | 0.74 | 0.16 | 0.11 | 0.37 | 1.2 x | 4.1 x | 31 KB |
| pugixml | 0.41 | 0.45 | 0.41 | 0.41 | 1.31 | 0.27 | 0.17 | 0.78 | 1.1 x | 2.9 x | 20 KB |
| pugixml, in place | 0.41 | 0.44 | 0.42 | 0.42 | 1.34 | 0.25 | 0.17 | 0.81 | 0.1 x | 1.9 x | 20 KB |
| tinyxml2 | 0.15 | 0.17 | 0.15 | - | 0.35 | 0.14 | 0.06 | 0.22 | 1.1 x | 4.8 x | 20 KB |
| expat | 0.07 | 0.10 | 0.10 | 0.09 | 0.27 | 0.06 | 0.05 | 0.11 | 0 | 0 | 132 KB |
| libxml2 | 0.06 | 0.08 | 0.08 | - | 0.15 | 0.04 | 0.04 | 0.09 | 1.7 x | 10.4 x | 168 KB |

### Speed with JSON

x86-64:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Numbers | Small objects | Find | Memory, long texts | Memory, numbers | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsjson, C** | 1.30 | 1.50 | 1.40 | 1.39 | 8.24 | 0.48 | 0.56 | 5.69 | 0 | 0 | 21 KB |
| **tfsjson, C++** | 1.30 | 1.50 | 1.40 | 1.40 | 8.24 | 0.46 | 0.54 | 5.83 | 0 | 0 | 23 KB |
| simdjson, On-Demand | 1.23 | 1.29 | 1.13 | 1.11 | 4.30 | 0.29 | 0.53 | 3.86 | 5.7 x | 5.7 x | 544 KB |
| RapidJSON, SAX (events), in place | 0.91 | 0.94 | 0.89 | 0.89 | 6.76 | 0.33 | 0.45 | 1.01 | 0 | 0 | 13 KB |
| yyjson, in place | 0.81 | 0.90 | 0.81 | 0.71 | 1.73 | 0.31 | 0.49 | 1.08 | 2.7 x | 2.7 x | 105 KB |
| yyjson | 0.77 | 0.88 | 0.77 | 0.57 | 1.68 | 0.31 | 0.48 | 0.98 | 3.7 x | 3.7 x | 105 KB |
| RapidJSON, DOM (tree), in place | 0.69 | 0.83 | 0.74 | 0.63 | 6.40 | 0.28 | 0.36 | 0.92 | < 0.1 x | 3.4 x | 18 KB |
| RapidJSON, SAX (events) | 0.63 | 0.68 | 0.66 | 0.66 | 4.12 | 0.33 | 0.36 | 0.71 | 0 | 0 | 16 KB |
| RapidJSON, DOM (tree) | 0.47 | 0.56 | 0.50 | 0.43 | 3.60 | 0.28 | 0.27 | 0.59 | 1.0 x | 3.4 x | 21 KB |
| cJSON | 0.23 | 0.23 | 0.15 | 0.19 | 0.71 | 0.06 | 0.09 | 0.17 | 1.1 x | 7.4 x | 7 KB |
| jsmn | 0.18 | 0.19 | 0.18 | 0.17 | 0.23 | 0.07 | 0.14 | 0.22 | < 0.1 x | 2.0 x | 7 KB |
| nlohmann/json | 0.08 | 0.07 | 0.06 | 0.06 | 0.17 | 0.05 | 0.05 | 0.06 | 1.1 x | 3.3 x | 83 KB |

ARM64:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Numbers | Small objects | Find | Memory, long texts | Memory, numbers | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsjson, C** | 1.50 | 1.71 | 1.71 | 1.71 | 7.34 | 0.53 | 0.68 | 5.40 | 0 | 0 | 19 KB |
| **tfsjson, C++** | 1.45 | 1.66 | 1.67 | 1.67 | 7.34 | 0.49 | 0.65 | 5.41 | 0 | 0 | 20 KB |
| yyjson, in place | 1.11 | 1.26 | 1.25 | 1.18 | 2.44 | 0.43 | 0.67 | 1.58 | 2.7 x | 2.7 x | 93 KB |
| yyjson | 1.06 | 1.23 | 1.21 | 1.09 | 2.35 | 0.43 | 0.66 | 1.50 | 3.7 x | 3.7 x | 93 KB |
| RapidJSON, SAX (events), in place | 1.12 | 1.17 | 1.17 | 1.18 | 6.20 | 0.41 | 0.58 | 1.23 | 0 | 0 | 13 KB |
| simdjson, On-Demand | 0.99 | 1.04 | 1.04 | 1.03 | 2.18 | 0.37 | 0.47 | 2.21 | 5.7 x | 5.7 x | 164 KB |
| RapidJSON, DOM (tree), in place | 0.81 | 0.96 | 0.95 | 0.89 | 5.90 | 0.34 | 0.42 | 1.11 | 0.1 x | 5.0 x | 18 KB |
| RapidJSON, SAX (events) | 0.87 | 0.96 | 0.95 | 0.96 | 5.01 | 0.42 | 0.48 | 1.04 | 0 | 0 | 16 KB |
| RapidJSON, DOM (tree) | 0.62 | 0.73 | 0.72 | 0.67 | 4.34 | 0.34 | 0.33 | 0.81 | 1.1 x | 5.0 x | 21 KB |
| jsmn | 0.22 | 0.22 | 0.22 | 0.22 | 0.24 | 0.09 | 0.16 | 0.27 | < 0.1 x | 2.0 x | 6 KB |
| cJSON | 0.22 | 0.22 | 0.23 | 0.22 | 0.95 | 0.06 | 0.08 | 0.24 | 1.1 x | 7.4 x | 7 KB |
| nlohmann/json | 0.09 | 0.09 | 0.09 | 0.08 | 0.21 | 0.06 | 0.06 | 0.09 | 1.1 x | 3.3 x | 79 KB |

WebAssembly:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Numbers | Small objects | Find | Memory, long texts | Memory, numbers | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsjson, C** | 0.94 | 1.06 | 0.99 | 0.99 | 6.04 | 0.36 | 0.42 | 3.74 | 0 | 0 | 30 KB |
| **tfsjson, C++** | 0.93 | 1.05 | 0.99 | 0.98 | 6.05 | 0.33 | 0.42 | 3.74 | 0 | 0 | 32 KB |
| yyjson, in place | 0.59 | 0.63 | 0.57 | 0.58 | 1.35 | 0.27 | 0.34 | 0.87 | 2.7 x | 2.7 x | 85 KB |
| RapidJSON, SAX (events), in place | 0.60 | 0.62 | 0.60 | 0.60 | 4.89 | 0.28 | 0.27 | 0.66 | 0 | 0 | 11 KB |
| yyjson | 0.57 | 0.62 | 0.53 | 0.55 | 1.31 | 0.27 | 0.33 | 0.79 | 3.7 x | 3.7 x | 86 KB |
| RapidJSON, DOM (tree), in place | 0.42 | 0.47 | 0.43 | 0.43 | 4.22 | 0.23 | 0.19 | 0.58 | 0.1 x | 5.0 x | 14 KB |
| RapidJSON, SAX (events) | 0.43 | 0.46 | 0.45 | 0.45 | 3.11 | 0.29 | 0.23 | 0.50 | 0 | 0 | 12 KB |
| simdjson, On-Demand | 0.40 | 0.41 | 0.39 | - | 0.79 | 0.17 | 0.21 | 0.68 | 5.7 x | 5.7 x | 198 KB |
| RapidJSON, DOM (tree) | 0.31 | 0.35 | 0.32 | 0.33 | 2.68 | 0.23 | 0.17 | 0.40 | 1.1 x | 5.0 x | 15 KB |
| cJSON | 0.15 | 0.17 | 0.16 | 0.16 | 0.62 | 0.01 | 0.04 | 0.18 | 1.1 x | 4.5 x | 20 KB |
| jsmn | 0.16 | 0.16 | 0.15 | 0.15 | 0.32 | 0.01 | 0.05 | 0.32 | < 0.1 x | 2.0 x | 19 KB |
| nlohmann/json | 0.05 | 0.06 | 0.06 | - | 0.14 | 0.01 | 0.03 | 0.06 | 1.1 x | 3.3 x | 70 KB |

- All the columns with a speed except "Find": all the names, attributes and values are read, decoded, numbers
  converted to `double` with JSON.
- Mixed: list of books, indented, with short texts and numbers, some of the texts with entities or escape sequences.
  This is the closest to usual files. Some libraries need up to 11 GB of memory with 1 GB of content, use
  `make -C Source/Bench bench-others HUGE=` for not testing it.
- Long texts: list of paragraphs of 50 to 249 words. Attributes: elements with 5 attributes and no text. Numbers: array
  of numbers, most of them with 6 decimals. Small elements or objects: 3 or 4 short values in each of them. 100 KB each.
- Find: only one value at the end of the mixed content of 10 MB, tfsxml and tfsjson skip the rest without checking it.
- Memory: maximum allocated by the library while reading 10 MB of this kind of content, compared to the size of the
  content (0: less than 1%). The content itself is in memory for all of them, and is not counted.
  simdjson and yyjson reserve memory for the worst case, the system usually provides only what is really used: 1.0 and
  0.8 times the size of the content for simdjson, 1.0 and 2.6 times for yyjson, less than 0.1 and 1.6 times in place.
- Extra size: code and data added to a program reading everything, including the code using the
  library, compared to the same program without it. Unused functions are removed by
  the linker, the standard libraries are not counted.
- tfsxml and tfsjson provide the values without copy if there is nothing to decode, else they are decoded
  in a buffer of the caller (`view()` in C++). With most contents, a `std::string` for each value (`str()`) is 20 to 40%
  slower, and `view()` is 2 to 12% slower with a `std::string` than with `tfsxml::buffer` or `tfsjson::buffer`.
- tfsxml in C++: the program has the list of the elements with sub-elements. The other programs do not need it.
- In place: the library decodes the texts directly in the content, which is modified and must be kept.
- Each library has its own program, and all of them read the same documents: 1 of 10 MB, 100 of 100 KB, or about 8000 of
  1 KB. The documents are all different, as in most programs: if the same one is read again, the processor learns it
  by heart, and all the libraries look faster than they are.
- The documents are copied (or generated again, with 1 GB) before each measure, because some libraries modify them. The
  best of 2 ways to manage the memory freed after a big content (kept by the program, or given back to the system) is used.
- Most of the other libraries do more: they check the content, and some of them create a tree which can be read several times
  and in any order.
- tinyxml2 layer: same program as the one for tinyxml2, built with `tfsxml_tinyxml2.h`.
- RapidJSON, DOM: a tree with all the values is created, then read. SAX: no tree, a function of the caller is
  called for each value ("events"). Its option for SSE2 or NEON is used, SSE2 is converted by Emscripten with WebAssembly.
- tfsxml and tfsjson use SSE2, which is available with all the x86-64 processors, and AVX2 for the members of the JSON
  objects and for long or skipped content if the processor has it, chosen at runtime. They use NEON with ARM64 processors,
  and the SIMD instructions of WebAssembly with `-msimd128`.
- yyjson, pugixml and tinyxml2 have no SIMD code, simdjson has none for WebAssembly.
- "-": there is not enough memory for the library, a WebAssembly program is limited to 4 GB, content included. For example,
  tinyxml2 needs 3.3 GB in addition to the content.
- jsmn provides only the position of the values, they are decoded by the benchmark.
- simdjson uses the SIMD instructions of the processor, chosen at runtime (AVX-512 for this test). Its size
  includes the versions for several processors. Its parser is kept between the contents, as recommended.
- expat and libxml2 are built without their optional parts, with the same `-O2`.

## Comparison with other libraries

XML:

| Library | Pros | Cons |
|---|---|---|
| **tfsxml** | No allocation, the content can be provided in several chunks: it does not need to be whole in memory<br>Fastest with all the tested contents (1.11 to 1.33 GB/s with mixed content), for reading everything or only a part<br>Smallest (19 KB), C89 with a C++11 interface, 1 file and 1 header<br>What is before an error is provided | Few errors are reported<br>Content is read only once and in order, no tree (except with the tinyxml2 layer)<br>No custom entities, no writing |
| [pugixml](https://github.com/zeux/pugixml) | Fast (0.33 to 0.54 GB/s with mixed content)<br>Tree which can be modified, XPath, writing<br>UTF-16 and UTF-32 | Whole content in memory, plus 1.1 to 4.8 times its size<br>Some errors are not reported (attribute twice, 2 roots)<br>No custom entities |
| [tinyxml2](https://github.com/leethomason/tinyxml2) | Simple interface, tree which can be modified, writing<br>1 file and 1 header | Slow (0.11 to 0.15 GB/s with mixed content)<br>Whole content in memory, plus 1.3 to 8.5 times its size<br>Text after a CDATA section must be read separately<br>No custom entities |
| [expat](https://github.com/libexpat/libexpat) | Reports all the tested errors<br>Low memory, content in several chunks<br>Custom entities, several encodings | Slow (0.08 to 0.14 GB/s with mixed content)<br>Callbacks: the caller must keep the context<br>Big (158 KB) |
| [libxml2](https://github.com/GNOME/libxml2) | Reports all the tested errors, most complete: validation, XPath, HTML<br>Tree, events or reader, content in several chunks | Slowest (0.05 to 0.08 GB/s with mixed content)<br>Most memory with a tree (1.9 to 20.9 times the size of the content)<br>Biggest (216 KB, with only the parser) |

JSON:

| Library | Pros | Cons |
|---|---|---|
| **tfsjson** | No allocation, the content can be provided in several chunks: it does not need to be whole in memory<br>Fastest with all the tested contents (1.30 to 1.50 GB/s with mixed content), except small objects with some processors, and by far when only a part of the content is needed<br>Small (21 KB), C89 with a C++11 interface, 1 file and 1 header<br>What is before an error is provided | On recent AMD processors (Zen 4 and Zen 5), slower with small objects: yyjson in place is 5 to 10% faster, simdjson 2 to 17%, and about 10% more in comparison with the C++ interface<br>Few errors are reported<br>Content is read only once and in order, no tree<br>No writing |
| [simdjson](https://github.com/simdjson/simdjson) | Fast (1.11 to 1.29 GB/s with mixed content), close to tfsjson with a content of 1 KB on Intel processors with AVX-512, among the fastest with small objects (first on Zen 5)<br>Reports errors, in the part which is read | Biggest (544 KB), C++ only<br>Whole content in memory, plus 1.0 times its size (5.7 times are reserved), and it must be followed by 64 bytes |
| [yyjson](https://github.com/ibireme/yyjson) | Fast (0.57 to 0.88 GB/s with mixed content, 0.71 to 0.90 GB/s if it is decoded in place), without SIMD code, among the fastest with small objects (first on Zen 4)<br>C89, 1 file and 1 header<br>Reports errors, tree, writing | Big (105 KB)<br>Whole content in memory, plus 1.0 to 2.6 times its size (3.7 times are reserved), or up to 1.6 times if it is decoded in place (2.7 times are reserved) |
| [RapidJSON](https://github.com/Tencent/rapidjson) | Tree (DOM, 0.43 to 0.56 GB/s with mixed content) or events (SAX, 0.63 to 0.68 GB/s), faster if it is decoded in place (0.63 to 0.83 and 0.89 to 0.94 GB/s)<br>Among the fastest with long texts if they are decoded in place<br>Small (13 to 21 KB)<br>Events are without allocation of the content<br>Reports errors, writing | C++ only<br>Whole content in memory, plus 1.0 to 3.4 times its size with a tree<br>Crashes with a very deep content, except with an option<br>No release since 2016 |
| [cJSON](https://github.com/DaveGamble/cJSON) | Smallest (7 KB), C89, 1 file and 1 header<br>Simple interface, tree which can be modified, writing | Slower (0.15 to 0.23 GB/s with mixed content)<br>Whole content in memory, plus 1.1 to 7.4 times its size<br>Text after the end is not reported |
| [jsmn](https://github.com/zserge/jsmn) | Small, 1 header, C<br>No allocation by the library itself | Strings and numbers are not decoded<br>Slow (0.17 to 0.19 GB/s with mixed content)<br>An array of all the values must be provided (up to 2 times the size of the content)<br>Very slow with a very deep content<br>No commit since 2021 |
| [nlohmann/json](https://github.com/nlohmann/json) | Most convenient interface in C++<br>Reports errors, tree which can be modified, writing, binary formats | Slowest (0.06 to 0.08 GB/s with mixed content)<br>Whole content in memory, plus 1.1 to 3.3 times its size<br>C++ only |

Handling of unusual XML content, with the options used for the benchmark ("nothing": error, and
no content is provided; "stops": error, but what is before is provided):

| Content | **tfsxml** | tinyxml2 | pugixml | expat | libxml2 |
|---|---|---|---|---|---|
| Truncated | Stops | Nothing | Stops | Stops | Nothing |
| End tag not matching (`<b>1</c>`) | Accepted | Nothing | Stops | Stops | Nothing |
| Lone `&`, unknown entity | Kept as is | Kept as is | Kept as is | Stops | Nothing |
| Entity of the DTD | Kept as is | Kept as is | Kept as is | Decoded | Decoded |
| Attribute twice | Both | Nothing | Both | Stops | Nothing |
| Attribute without quote (`x=1`) | Accepted | Nothing | Stops | Stops | Nothing |
| 2 roots | Both | Both | Both | Stops | Nothing |
| Text after the root | Ignored | Nothing | Ignored | Stops | Nothing |
| Invalid UTF-8 | Kept as is | Kept as is | Kept as is | Stops | Nothing |
| Maximum depth | 1023, deeper content is skipped | 498 | None found | None found | 256, or 2048 with an option |

Handling of unusual JSON content:

| Content | **tfsjson** | jsmn | cJSON | RapidJSON, DOM (tree) | nlohmann/json | yyjson | simdjson |
|---|---|---|---|---|---|---|---|
| Truncated | Stops | Nothing | Nothing | Nothing | Nothing | Nothing | Nothing |
| Comma at the end (`[1,2,]`) | Accepted | Accepted | Nothing | Nothing | Nothing | Nothing | Stops |
| Missing comma (`[1 2]`) | Stops | Accepted | Nothing | Nothing | Nothing | Nothing | Stops |
| Wrong closing bracket (`[1}`) | Accepted | Nothing | Nothing | Nothing | Nothing | Nothing | Stops |
| Comment | Stops | Nothing | Nothing | Nothing | Nothing | Nothing | Stops |
| Number with a leading 0 | Accepted | Accepted | Accepted | Nothing | Nothing | Nothing | Stops |
| Same name twice | Both | Both | Both | Both | Last one | Both | Both |
| Unknown escape sequence | Kept as is | Nothing | Nothing | Nothing | Nothing | Nothing | Stops |
| Lone surrogate (`\ud800`) | Replaced by U+FFFD | Accepted | Nothing | Nothing | Nothing | Nothing | Stops |
| Invalid UTF-8 | Kept as is | Kept as is | Kept as is | Kept as is | Nothing | Nothing | Nothing |
| BOM | Ignored | Nothing | Ignored | Nothing | Ignored | Nothing | Ignored |
| Text after the end | Stops | Nothing | Ignored | Nothing | Nothing | Nothing | Nothing |
| 2 values, one per line | Both | First one | First one | Nothing | Nothing | Nothing | Stops |
| Maximum depth | 1023, deeper content is skipped | None, but the time is quadratic | 1000 | None, crash with 1,000,000 levels | None found | None found | None found |

RapidJSON, nlohmann/json and yyjson have options for accepting some of them, e.g. comments.

| Library | License | Version tested |
|---|---|---|
| **tfsxml, tfsjson** | MIT | |
| tinyxml2 | zlib | 11.0.0 |
| pugixml | MIT | 1.16 |
| expat | MIT | 2.11.0 |
| libxml2 | MIT | 2.15.4 |
| jsmn | MIT | 25647e6 |
| cJSON | MIT | 1.7.19 |
| RapidJSON | MIT | 297637b |
| nlohmann/json | MIT | 3.12.0 |
| yyjson | MIT | 0.13.0 |
| simdjson | Apache-2.0 or MIT | 5.6.0 |

## License

MIT, see [License.txt](License.txt).

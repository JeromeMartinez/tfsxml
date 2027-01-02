# tfsxml

Tiny Fast Streamable XML parser

- **Tiny**: 1 C file and 1 header (with a [C++ interface](#c) too), C89, no allocation, no dependency
  (`memchr()` from the C library is used for speed, `TFSXML_NO_LIBC` removes it, `TFSXML_NO_WORD`
  removes the search by blocks of 8 to 64 bytes, `TFSXML_NO_SSE2` removes only SSE2 and AVX2,
  `TFSXML_NO_NEON` removes only NEON, `TFSXML_NO_AVX2` removes only AVX2, which is used for long content if the processor has it)
- **Fast**: no copy, no tree, the content is decoded only on request,
  long content is scanned by blocks of up to 64 bytes
- **Streamable**: the content can be provided in several chunks, the parser
  says when it needs more data and resumes where it stopped, so a 32-bit program
  can read a document of more than 4 GiB

Used by [MediaInfoLib](https://github.com/MediaArea/MediaInfoLib) for ADM,
XMP and other XML based metadata.

A [compatibility layer with the tinyxml2 API](Source/Doc/TinyXml2.md)
(C++, read-only DOM, same results as tinyxml2 6.2.0) is also provided.

A [JSON parser](#json) with the same principles, tfsjson, is also provided, with a
[compatibility layer with the simdjson API](Source/Doc/Simdjson.md) (C++,
On-Demand, same results as simdjson 5.6.0).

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

The size of the document is not limited. With a 32-bit program, or a WebAssembly one,
a document of more than 4 GiB must be provided in chunks: only each name or value which
is read must be in a single buffer, longer ones can be skipped.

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
entered levels. Lengths are `size_t` (they were `unsigned`), so they must be
converted for `printf()` (`%.*s` with `(int)s.len`), and the function given to
`tfsxml_decode()` must receive a `size_t`. Other functions are the same.

The tinyxml2 and simdjson compatibility layers (`tfsxml_tinyxml2` and
`tfsjson_simdjson` libraries, C++11) are built by default,
`-DTFSXML_BUILD_TINYXML2=OFF` and `-DTFSXML_BUILD_SIMDJSON=OFF` (CMake) or
`--disable-tinyxml2` and `--disable-simdjson` (GNU autotools) disable them.

## Tests

The regression test tool checks the API, the expected traces of the test files,
and that the results do not depend on how the content is split in chunks. A
fuzzer is also available. The tinyxml2 and simdjson compatibility layers have their
own expected results, and can be compared with tinyxml2 and simdjson.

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

- x86-64: virtual machine with an Intel Xeon at 2.8 GHz, GCC 13.3 with `-O2`
- ARM64: Neoverse-N2 (machine of GitHub Actions), GCC 15.2 with `-O2`
- WebAssembly: Emscripten 4.0.9 with `-O2 -msimd128 -msse2`, Node.js 26, same machine as x86-64

### Speed with XML

x86-64:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Attributes | Small elements | Find | Memory, long texts | Memory, attributes | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsxml, C** | 1.43 | 1.67 | 1.59 | 1.53 | 8.83 | 1.33 | 0.61 | 3.29 | 0 | 0 | 20 KB |
| **tfsxml, C++** | 1.52 | 1.85 | 1.76 | 1.68 | 8.97 | 1.26 | 0.72 | 3.34 | 0 | 0 | 21 KB |
| **tfsxml, tinyxml2 layer** | 0.83 | 1.07 | 0.78 | 0.53 | 4.46 | 0.60 | 0.45 | 1.22 | 1.2 x | 5.0 x | 34 KB |
| pugixml, in place | 0.57 | 0.64 | 0.57 | 0.41 | 2.16 | 0.48 | 0.25 | 0.95 | 0.1 x | 3.8 x | 29 KB |
| pugixml | 0.55 | 0.63 | 0.53 | 0.36 | 2.06 | 0.48 | 0.24 | 0.86 | 1.1 x | 4.8 x | 29 KB |
| tinyxml2 | 0.15 | 0.16 | 0.13 | 0.12 | 0.55 | 0.14 | 0.06 | 0.16 | 1.3 x | 8.5 x | 41 KB |
| expat | 0.08 | 0.13 | 0.14 | 0.13 | 0.28 | 0.09 | 0.08 | 0.14 | 0 | 0 | 158 KB |
| libxml2 | 0.06 | 0.07 | 0.06 | 0.08 | 0.21 | 0.04 | 0.04 | 0.06 | 1.9 x | 20.9 x | 215 KB |

ARM64:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Attributes | Small elements | Find | Memory, long texts | Memory, attributes | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsxml, C** | 1.35 | 1.60 | 1.60 | 1.60 | 7.09 | 1.40 | 0.57 | 3.70 | 0 | 0 | 19 KB |
| **tfsxml, C++** | 1.37 | 1.61 | 1.62 | 1.62 | 7.14 | 1.25 | 0.64 | 3.70 | 0 | 0 | 20 KB |
| **tfsxml, tinyxml2 layer** | 0.90 | 1.08 | 1.07 | 0.93 | 3.49 | 0.62 | 0.48 | 1.66 | 1.2 x | 5.0 x | 31 KB |
| pugixml, in place | 0.73 | 0.81 | 0.80 | 0.76 | 2.76 | 0.46 | 0.29 | 1.30 | 0.1 x | 3.8 x | 28 KB |
| pugixml | 0.70 | 0.79 | 0.78 | 0.72 | 2.63 | 0.45 | 0.29 | 1.24 | 1.1 x | 4.8 x | 28 KB |
| tinyxml2 | 0.17 | 0.18 | 0.17 | 0.16 | 0.53 | 0.16 | 0.06 | 0.21 | 1.3 x | 8.5 x | 40 KB |
| expat | 0.11 | 0.15 | 0.15 | 0.15 | 0.32 | 0.09 | 0.08 | 0.16 | 0 | 0 | 144 KB |
| libxml2 | 0.08 | 0.09 | 0.10 | 0.10 | 0.24 | 0.05 | 0.04 | 0.10 | 1.9 x | 20.9 x | 223 KB |

WebAssembly:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Attributes | Small elements | Find | Memory, long texts | Memory, attributes | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsxml, C** | 0.98 | 1.13 | 1.08 | 1.07 | 5.56 | 0.96 | 0.40 | 2.53 | 0 | 0 | 17 KB |
| **tfsxml, C++** | 0.95 | 1.14 | 1.08 | 1.02 | 6.01 | 0.82 | 0.38 | 2.54 | 0 | 0 | 18 KB |
| **tfsxml, tinyxml2 layer** | 0.47 | 0.57 | 0.50 | 0.50 | 1.32 | 0.35 | 0.30 | 0.89 | 1.1 x | 3.4 x | 29 KB |
| pugixml | 0.45 | 0.50 | 0.47 | 0.47 | 1.32 | 0.35 | 0.21 | 0.80 | 1.1 x | 2.9 x | 20 KB |
| pugixml, in place | 0.45 | 0.50 | 0.48 | 0.47 | 1.36 | 0.32 | 0.21 | 0.82 | 0.1 x | 1.9 x | 20 KB |
| tinyxml2 | 0.15 | 0.17 | 0.15 | - | 0.34 | 0.16 | 0.06 | 0.21 | 1.1 x | 4.8 x | 20 KB |
| expat | 0.07 | 0.10 | 0.10 | 0.10 | 0.26 | 0.06 | 0.06 | 0.11 | 0 | 0 | 133 KB |
| libxml2 | 0.06 | 0.08 | 0.08 | - | 0.14 | 0.04 | 0.04 | 0.09 | 1.7 x | 10.4 x | 168 KB |

### Speed with JSON

x86-64:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Numbers | Small objects | Find | Memory, long texts | Memory, numbers | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsjson, C** | 1.60 | 1.82 | 1.77 | 1.69 | 8.39 | 0.54 | 0.72 | 5.93 | 0 | 0 | 21 KB |
| **tfsjson, C++** | 1.48 | 1.70 | 1.64 | 1.57 | 8.43 | 0.50 | 0.65 | 5.92 | 0 | 0 | 22 KB |
| **tfsjson, simdjson layer** | 1.26 | 1.43 | 1.29 | 1.13 | 6.37 | 0.48 | 0.58 | 5.94 | 2.0 x | 0 | 32 KB |
| simdjson, On-Demand | 1.34 | 1.45 | 1.37 | 1.26 | 3.53 | 0.41 | 0.66 | 2.86 | 5.7 x | 5.7 x | 544 KB |
| RapidJSON, SAX (events), in place | 1.04 | 1.06 | 1.02 | 1.01 | 6.95 | 0.37 | 0.54 | 1.02 | 0 | 0 | 11 KB |
| yyjson, in place | 0.91 | 1.02 | 0.96 | 0.78 | 1.75 | 0.35 | 0.63 | 1.12 | 2.7 x | 2.7 x | 105 KB |
| yyjson | 0.87 | 0.99 | 0.89 | 0.62 | 1.69 | 0.35 | 0.61 | 1.04 | 3.7 x | 3.7 x | 105 KB |
| RapidJSON, DOM (tree), in place | 0.77 | 0.93 | 0.87 | 0.69 | 6.58 | 0.31 | 0.45 | 0.96 | < 0.1 x | 3.4 x | 17 KB |
| RapidJSON, SAX (events) | 0.68 | 0.73 | 0.70 | 0.71 | 4.15 | 0.37 | 0.39 | 0.71 | 0 | 0 | 14 KB |
| RapidJSON, DOM (tree) | 0.49 | 0.59 | 0.55 | 0.45 | 3.60 | 0.30 | 0.31 | 0.60 | 1.0 x | 3.4 x | 20 KB |
| cJSON | 0.24 | 0.24 | 0.18 | 0.20 | 0.71 | 0.06 | 0.09 | 0.19 | 1.1 x | 7.4 x | 5 KB |
| jsmn | 0.18 | 0.19 | 0.18 | 0.18 | 0.23 | 0.07 | 0.14 | 0.22 | < 0.1 x | 2.0 x | 6 KB |
| nlohmann/json | 0.08 | 0.08 | 0.07 | 0.06 | 0.17 | 0.06 | 0.05 | 0.07 | 1.1 x | 3.3 x | 84 KB |

ARM64:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Numbers | Small objects | Find | Memory, long texts | Memory, numbers | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsjson, C** | 1.61 | 1.84 | 1.85 | 1.84 | 7.25 | 0.58 | 0.83 | 5.39 | 0 | 0 | 18 KB |
| **tfsjson, C++** | 1.54 | 1.79 | 1.80 | 1.80 | 7.27 | 0.54 | 0.79 | 5.39 | 0 | 0 | 20 KB |
| **tfsjson, simdjson layer** | 1.18 | 1.33 | 1.32 | 1.31 | 3.80 | 0.53 | 0.66 | 5.39 | 2.0 x | 0 | 29 KB |
| yyjson, in place | 1.20 | 1.37 | 1.35 | 1.23 | 2.46 | 0.49 | 0.83 | 1.57 | 2.7 x | 2.7 x | 92 KB |
| yyjson | 1.14 | 1.34 | 1.29 | 1.12 | 2.36 | 0.49 | 0.82 | 1.49 | 3.7 x | 3.7 x | 92 KB |
| simdjson, On-Demand | 1.13 | 1.21 | 1.20 | 1.19 | 2.20 | 0.51 | 0.61 | 2.19 | 5.7 x | 5.7 x | 165 KB |
| RapidJSON, SAX (events), in place | 1.15 | 1.20 | 1.19 | 1.20 | 6.22 | 0.46 | 0.63 | 1.23 | 0 | 0 | 11 KB |
| RapidJSON, DOM (tree), in place | 0.86 | 1.01 | 0.99 | 0.91 | 5.97 | 0.38 | 0.48 | 1.11 | 0.1 x | 5.0 x | 16 KB |
| RapidJSON, SAX (events) | 0.90 | 0.99 | 1.00 | 1.00 | 5.07 | 0.48 | 0.50 | 1.04 | 0 | 0 | 14 KB |
| RapidJSON, DOM (tree) | 0.65 | 0.77 | 0.75 | 0.69 | 4.37 | 0.38 | 0.37 | 0.82 | 1.1 x | 5.0 x | 20 KB |
| jsmn | 0.22 | 0.22 | 0.22 | 0.22 | 0.24 | 0.09 | 0.17 | 0.28 | < 0.1 x | 2.0 x | 5 KB |
| cJSON | 0.23 | 0.22 | 0.23 | 0.22 | 0.93 | 0.06 | 0.08 | 0.24 | 1.1 x | 7.4 x | 6 KB |
| nlohmann/json | 0.09 | 0.09 | 0.08 | 0.08 | 0.17 | 0.07 | 0.07 | 0.09 | 1.1 x | 3.3 x | 80 KB |

WebAssembly:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Numbers | Small objects | Find | Memory, long texts | Memory, numbers | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsjson, C** | 1.14 | 1.31 | 1.24 | 1.20 | 5.66 | 0.38 | 0.53 | 3.72 | 0 | 0 | 32 KB |
| **tfsjson, C++** | 1.04 | 1.21 | 1.15 | 1.11 | 6.01 | 0.34 | 0.47 | 3.71 | 0 | 0 | 33 KB |
| **tfsjson, simdjson layer** | 0.76 | 0.86 | 0.75 | 0.73 | 2.91 | 0.32 | 0.36 | 3.72 | 2.0 x | 0 | 42 KB |
| yyjson, in place | 0.70 | 0.77 | 0.73 | 0.70 | 1.36 | 0.30 | 0.48 | 0.88 | 2.7 x | 2.7 x | 87 KB |
| yyjson | 0.68 | 0.77 | 0.69 | 0.66 | 1.32 | 0.30 | 0.48 | 0.83 | 3.7 x | 3.7 x | 87 KB |
| RapidJSON, SAX (events), in place | 0.64 | 0.67 | 0.65 | 0.64 | 5.04 | 0.32 | 0.30 | 0.66 | 0 | 0 | 11 KB |
| RapidJSON, DOM (tree), in place | 0.48 | 0.57 | 0.53 | 0.51 | 4.44 | 0.26 | 0.24 | 0.59 | 0.1 x | 5.0 x | 15 KB |
| RapidJSON, SAX (events) | 0.46 | 0.49 | 0.48 | 0.48 | 3.21 | 0.31 | 0.26 | 0.49 | 0 | 0 | 13 KB |
| simdjson, On-Demand | 0.44 | 0.46 | 0.44 | - | 0.81 | 0.19 | 0.24 | 0.72 | 5.7 x | 5.7 x | 203 KB |
| RapidJSON, DOM (tree) | 0.34 | 0.40 | 0.36 | 0.36 | 2.80 | 0.26 | 0.20 | 0.40 | 1.1 x | 5.0 x | 16 KB |
| cJSON | 0.15 | 0.17 | 0.16 | 0.16 | 0.61 | 0.01 | 0.04 | 0.18 | 1.1 x | 4.5 x | 21 KB |
| jsmn | 0.15 | 0.16 | 0.15 | 0.15 | 0.33 | 0.01 | 0.05 | 0.30 | < 0.1 x | 2.0 x | 19 KB |
| nlohmann/json | 0.06 | 0.06 | 0.06 | - | 0.14 | 0.01 | 0.03 | 0.06 | 1.1 x | 3.3 x | 72 KB |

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
  simdjson, its layer and yyjson reserve memory for the worst case, the system usually provides only what is really used: 1.0
  and 0.9 times the size of the content for simdjson (1.1 times with the mixed content), 1.0 and less than 0.1 times for its
  layer (2.0 times with the mixed content), 1.0 and 2.7 times for yyjson, less than 0.1 and 1.7 times in place.
- Extra size: code and data added to a program reading everything, including the code using the
  library, compared to the same program without it. Unused functions are removed by
  the linker, the standard libraries are not counted.
- tfsxml and tfsjson provide the values without copy if there is nothing to decode, else they are decoded
  in a buffer of the caller (`view()` in C++). With most contents, a `std::string` for each value (`str()`) is 30 to 45%
  slower, and `view()` is 0 to 12% slower with a `std::string` than with `tfsxml::buffer` or `tfsjson::buffer`.
- tfsxml in C++: the program has the list of the elements with sub-elements. The other programs do not need it.
- In place: the library decodes the texts directly in the content, which is modified and must be kept.
- Each library has its own program, and all of them read the same documents: 1 of 10 MB, 100 of 100 KB, or about 8000 of
  1 KB. The documents are all different, as in most programs: if the same one is read again, the processor learns it
  by heart, and all the libraries look faster than they are.
- The documents are copied (or generated again, with 1 GB) before each measure, because some libraries modify them. The
  best of 2 ways to manage the memory freed after a big content (kept by the program, or given back to the system) is used.
- Most of the other libraries do more: they check the content, and some of them create a tree which can be read several times
  and in any order.
- tinyxml2 and simdjson layers: same programs as the ones for tinyxml2 and simdjson, built with `tfsxml_tinyxml2.h` and
  `tfsjson_simdjson.h`.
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
| **tfsxml** | No allocation, the content can be provided in several chunks: it does not need to be whole in memory, a 32-bit program can read more than 4 GiB<br>Fastest with all the tested contents (1.43 to 1.67 GB/s with mixed content), for reading everything or only a part<br>Smallest (20 KB), C89 with a C++11 interface, 1 file and 1 header<br>What is before an error is provided | Few errors are reported<br>Content is read only once and in order, no tree (except with the tinyxml2 layer)<br>No custom entities, no writing |
| [pugixml](https://github.com/zeux/pugixml) | Fast (0.36 to 0.63 GB/s with mixed content)<br>Tree which can be modified, XPath, writing<br>UTF-16 and UTF-32 | Whole content in memory, plus 1.1 to 4.8 times its size<br>Some errors are not reported (attribute twice, 2 roots)<br>No custom entities |
| [tinyxml2](https://github.com/leethomason/tinyxml2) | Simple interface, tree which can be modified, writing<br>1 file and 1 header | Slow (0.12 to 0.16 GB/s with mixed content)<br>Whole content in memory, plus 1.3 to 8.5 times its size<br>Text after a CDATA section must be read separately<br>No custom entities |
| [expat](https://github.com/libexpat/libexpat) | Reports all the tested errors<br>Low memory, content in several chunks<br>Custom entities, several encodings | Slow (0.08 to 0.14 GB/s with mixed content)<br>Callbacks: the caller must keep the context<br>Big (158 KB) |
| [libxml2](https://github.com/GNOME/libxml2) | Reports all the tested errors, most complete: validation, XPath, HTML<br>Tree, events or reader, content in several chunks | Slowest (0.06 to 0.08 GB/s with mixed content)<br>Most memory with a tree (1.9 to 20.9 times the size of the content)<br>Biggest (215 KB, with only the parser) |

JSON:

| Library | Pros | Cons |
|---|---|---|
| **tfsjson** | No allocation, the content can be provided in several chunks: it does not need to be whole in memory, a 32-bit program can read more than 4 GiB<br>Fastest with all the tested contents (1.60 to 1.82 GB/s with mixed content), except small objects with some processors, and by far when only a part of the content is needed<br>Small (21 KB), C89 with a C++11 interface, 1 file and 1 header<br>What is before an error is provided<br>[Layer with the API of simdjson](Source/Doc/Simdjson.md) (32 KB): reports errors, in the part which is read, and the values can be read in any order | With recent x86-64 processors having AVX-512, simdjson is as fast with mixed content, and faster with small objects: 7 to 10% on Intel, about 30% on AMD (Zen 4 and Zen 5), where yyjson is also 20 to 30% faster<br>Few errors are reported, and content is read only once and in order (except with the simdjson layer)<br>No tree, no writing |
| [simdjson](https://github.com/simdjson/simdjson) | Fast (1.26 to 1.45 GB/s with mixed content), first with small objects with recent x86-64 processors<br>Reports errors, in the part which is read | Biggest (544 KB), C++ only<br>Whole content in memory, plus 1.0 times its size (5.7 times are reserved), and it must be followed by 64 bytes<br>At most 4 GiB, also with a 64-bit program |
| [yyjson](https://github.com/ibireme/yyjson) | Fast (0.62 to 0.99 GB/s with mixed content, 0.78 to 1.02 GB/s if it is decoded in place), without SIMD code, among the fastest with small objects<br>C89, 1 file and 1 header<br>Reports errors, tree, writing | Big (105 KB)<br>Whole content in memory, plus 1.0 to 2.7 times its size (3.7 times are reserved), or up to 1.7 times if it is decoded in place (2.7 times are reserved) |
| [RapidJSON](https://github.com/Tencent/rapidjson) | Tree (DOM, 0.45 to 0.59 GB/s with mixed content) or events (SAX, 0.68 to 0.73 GB/s), faster if it is decoded in place (0.69 to 0.93 and 1.01 to 1.06 GB/s)<br>Among the fastest with long texts if they are decoded in place<br>Small (11 to 20 KB)<br>Events are without allocation of the content<br>Reports errors, writing | C++ only<br>Whole content in memory, plus 1.0 to 3.4 times its size with a tree<br>Crashes with a very deep content, except with an option<br>No release since 2016 |
| [cJSON](https://github.com/DaveGamble/cJSON) | Smallest (5 KB), C89, 1 file and 1 header<br>Simple interface, tree which can be modified, writing | Slower (0.18 to 0.24 GB/s with mixed content)<br>Whole content in memory, plus 1.1 to 7.4 times its size<br>Text after the end is not reported |
| [jsmn](https://github.com/zserge/jsmn) | Small, 1 header, C<br>No allocation by the library itself | Strings and numbers are not decoded<br>Slow (0.18 to 0.19 GB/s with mixed content)<br>An array of all the values must be provided (up to 2 times the size of the content)<br>At most 2 GiB, also with a 64-bit program<br>Very slow with a very deep content<br>No commit since 2021 |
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
| More than 4 GiB, 32-bit program | Read in chunks | Not possible | Not possible | Read in chunks | Read in chunks |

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
| More than 4 GiB, 64-bit program | Read | Nothing | Read | Read | Read | Read | Nothing |
| More than 4 GiB, 32-bit program | Read in chunks | Not possible | Not possible | Read in chunks, only with SAX | Read in chunks, only with SAX | Not possible | Not possible |

RapidJSON, nlohmann/json and yyjson have options for accepting some of them, e.g. comments. The simdjson layer of tfsjson
has the results of simdjson, except that it stops with invalid UTF-8, and that at most 1023 levels can be read.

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

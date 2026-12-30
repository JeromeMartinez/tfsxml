# tfsxml

Tiny Fast Streamable XML parser

- **Tiny**: 1 C file and 1 header, C89, no allocation, no dependency
  (`memchr()` from the C library is used for speed, `TFSXML_NO_LIBC` removes it, `TFSXML_NO_WORD`
  removes the search by blocks of 8 to 64 bytes, `TFSXML_NO_SSE2` removes only SSE2 and AVX2,
  `TFSXML_NO_NEON` removes only NEON, `TFSXML_NO_AVX2` removes only AVX2, which is used for long content if the processor has it)
- **Fast**: no copy, no tree, the content is decoded only on request,
  long content is scanned with `memchr()`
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
enough). `tfsxml_to_int64()`, `tfsxml_to_uint64()`, `tfsxml_to_double()` and
`tfsxml_to_bool()` convert a value without copy and whatever is the locale,
they return `-1` if it is not possible.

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

`tfsxml.hpp` and `tfsjson.hpp` (C++11, header only, optional) provide the same
parsers as loops, without tree in memory. What is not read is skipped:

```cpp
#include "tfsxml/tfsxml.hpp"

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
is decoded, in the string provided by the caller, which can be used again for the next one:

```cpp
std::string decoded;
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

Speed in MB of content per second, higher is better. One thread, best of several runs. tfsxml
and tfsjson are first, then the other libraries from the fastest to the slowest one with the
mixed content of 100 KB. All the libraries must provide the same content, this is checked. Virtual machine with an Intel Xeon at 2.6 GHz, Ubuntu 24.04,
GCC 13.3 with `-O2`.

XML:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Attributes | Small elements | Find | Memory, long texts | Memory, attributes | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsxml, C** | 1000 | 1173 | 1058 | 1039 | 8138 | 1029 | 404 | 3116 | 0 | 0 | 17.2 KB |
| **tfsxml, C++** | 1071 | 1278 | 1095 | 1095 | 8150 | 887 | 449 | 3046 | 0 | 0 | 18.5 KB |
| **tfsxml, tinyxml2 layer** | 300 | 385 | 300 | 228 | 1224 | 237 | 135 | 495 | 2.0 x | 7.2 x | 36.3 KB |
| pugixml, in place | 611 | 623 | 504 | 385 | 2428 | 402 | 224 | 942 | 0.1 x | 3.8 x | 29.3 KB |
| pugixml | 593 | 617 | 467 | 325 | 2293 | 398 | 222 | 819 | 1.1 x | 4.8 x | 29.3 KB |
| tinyxml2 | 152 | 163 | 125 | 114 | 565 | 136 | 57 | 160 | 1.3 x | 8.5 x | 41.3 KB |
| expat | 84 | 138 | 133 | 133 | 304 | 85 | 78 | 142 | 0 | 0 | 158.3 KB |
| libxml2 | 61 | 78 | 57 | 56 | 227 | 39 | 37 | 60 | 1.9 x | 20.9 x | 215.9 KB |

JSON:

| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB | Mixed, 1 GB | Long texts | Numbers | Small objects | Find | Memory, long texts | Memory, numbers | Extra size |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsjson, C** | 1444 | 1498 | 1288 | 1297 | 11733 | 482 | 538 | 5236 | 0 | 0 | 20.0 KB |
| **tfsjson, C++** | 1411 | 1481 | 1254 | 1250 | 11120 | 471 | 531 | 5004 | 0 | 0 | 21.5 KB |
| simdjson, On-Demand | 1525 | 1470 | 1126 | 1091 | 7327 | 311 | 540 | 3602 | 5.7 x | 5.7 x | 543.6 KB |
| yyjson, in place | 1258 | 1405 | 811 | 702 | 2736 | 362 | 543 | 1077 | 2.7 x | 2.7 x | 105.4 KB |
| yyjson | 1186 | 1355 | 724 | 576 | 2574 | 348 | 537 | 934 | 3.7 x | 3.7 x | 105.4 KB |
| RapidJSON, SAX (events), in place | 1317 | 1282 | 883 | 881 | 11434 | 354 | 467 | 1001 | 0 | 0 | 13.2 KB |
| RapidJSON, DOM (tree), in place | 940 | 1113 | 716 | 621 | 10775 | 311 | 371 | 888 | < 0.1 x | 3.4 x | 18.0 KB |
| RapidJSON, SAX (events) | 802 | 806 | 652 | 655 | 5230 | 361 | 368 | 708 | 0 | 0 | 16.0 KB |
| RapidJSON, DOM (tree) | 597 | 655 | 491 | 420 | 4585 | 300 | 285 | 581 | 1.0 x | 3.4 x | 21.2 KB |
| cJSON | 269 | 257 | 145 | 158 | 850 | 64 | 90 | 167 | 1.1 x | 7.4 x | 6.6 KB |
| jsmn | 199 | 196 | 175 | 172 | 565 | 74 | 140 | 218 | < 0.1 x | 2.0 x | 7.0 KB |
| nlohmann/json | 82 | 78 | 60 | 59 | 174 | 53 | 53 | 62 | 1.1 x | 3.3 x | 83.1 KB |

Other platforms, with the fastest libraries of the tables above and tinyxml2, same contents (100 KB, 10 MB for "find"):

| Library | ARM64, mixed | ARM64, long texts | ARM64, attributes | ARM64, small elements | ARM64, find | WebAssembly, mixed | WebAssembly, long texts | WebAssembly, attributes | WebAssembly, small elements | WebAssembly, find |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsxml, C** | 1264 | 6023 | 1110 | 423 | 3680 | 816 | 3408 | 462 | 269 | 2260 |
| **tfsxml, C++** | 1326 | 5941 | 1042 | 492 | 3680 | 854 | 2637 | 474 | 330 | 2285 |
| **tfsxml, tinyxml2 layer** | 386 | 850 | 268 | 151 | 609 | 258 | 613 | 166 | 107 | 347 |
| pugixml, in place | 774 | 3034 | 413 | 272 | 1282 | 506 | 1520 | 257 | 179 | 823 |
| tinyxml2 | 177 | 532 | 155 | 63 | 203 | 173 | 359 | 143 | 62 | 215 |

| Library | ARM64, mixed | ARM64, long texts | ARM64, numbers | ARM64, small objects | ARM64, find | WebAssembly, mixed | WebAssembly, long texts | WebAssembly, numbers | WebAssembly, small objects | WebAssembly, find |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **tfsjson, C** | 1478 | 8589 | 504 | 623 | 4947 | 1023 | 7235 | 362 | 403 | 3545 |
| **tfsjson, C++** | 1410 | 8153 | 468 | 595 | 4939 | 995 | 5091 | 325 | 404 | 3322 |
| yyjson, in place | 1518 | 3586 | 451 | 680 | 1564 | 771 | 1848 | 300 | 359 | 854 |
| RapidJSON, SAX (events), in place | 1279 | 7983 | 420 | 589 | 1230 | 485 | 6190 | 207 | 185 | 651 |
| simdjson, On-Demand | 1145 | 2464 | 376 | 481 | 1982 | 483 | 974 | 173 | 218 | 660 |

- All the columns with a speed except "Find": all the names, attributes and values are read, decoded, numbers
  converted to `double` with JSON.
- Mixed: list of books, indented, with short texts and numbers, some of the texts with entities or escape sequences.
  This is the closest to usual files. Some libraries need up to 12 GB of memory with 1 GB of content, use
  `make -C Source/Bench bench-others HUGE=` for not testing it.
- Long texts: list of paragraphs of 50 to 249 words. Attributes: elements with 5 attributes and no text. Numbers: array
  of numbers, most of them with 6 decimals. Small elements or objects: 3 or 4 short values in each of them. 100 KB each.
- Find: only one value at the end of the mixed content of 10 MB, tfsxml and tfsjson skip the rest without checking it.
- Memory: maximum allocated by the library while reading 10 MB of this kind of content, compared to the size of the
  content (0: less than 1%). The content itself is in memory for all of them, and is not counted.
- Extra size: code and data added to a program reading everything, including the code using the
  library, compared to the same program without it. Unused functions are removed by
  the linker, the standard libraries are not counted.
- tfsxml and tfsjson provide the values without copy if there is nothing to decode, else they are decoded
  in a buffer of the caller (`view()` in C++). A `std::string` for each value (`str()`) is 15 to 35% slower with most of contents.
- tfsxml in C++: the program has the list of the elements with sub-elements. The other programs do not need it.
- In place: the library decodes the texts directly in the content, which is modified and must be kept.
- Each library has its own program, with the same content copied again before each measure. The best of 2 ways to
  manage the memory freed after a big content (kept by the program, or given back to the system) is used.
- Most of the other libraries do more: they check the content, and some of them create a tree which can be read several times
  and in any order.
- tinyxml2 layer: same program as the one for tinyxml2, built with `tfsxml_tinyxml2.h`.
- RapidJSON, DOM: a tree with all the values is created, then read. SAX: no tree, a function of the caller is
  called for each value ("events"). Its option for SSE2 or NEON is used, SSE2 is converted by Emscripten with WebAssembly.
- tfsxml and tfsjson use SSE2, which is available with all the x86-64 processors, and AVX2 for the members of the JSON
  objects and for long or skipped content if the processor has it, chosen at runtime. They use NEON with ARM64 processors,
  and the SIMD instructions of WebAssembly with `-msimd128`.
- ARM64: Neoverse-N2 (machine of GitHub Actions), GCC 15.2 with `-O2`. WebAssembly: Emscripten 4.0.9 with `-O2 -msimd128`,
  Node.js 26, same machine as the first tables. yyjson, pugixml and tinyxml2 have no SIMD code, simdjson has none for WebAssembly.
- jsmn provides only the position of the values, they are decoded by the benchmark.
- simdjson uses the SIMD instructions of the processor, chosen at runtime (AVX-512 for this test). Its size
  includes the versions for several processors. Its parser is kept between the contents, as recommended.
- expat and libxml2 are built without their optional parts, with the same `-O2`.

## Comparison with other libraries

XML:

| Library | Pros | Cons |
|---|---|---|
| **tfsxml** | No allocation, the content can be provided in several chunks: it does not need to be whole in memory<br>Fastest with all the tested contents (1000 to 1173 MB/s with mixed content), for reading everything or only a part<br>Smallest (17 KB), C89, 1 file and 1 header<br>What is before an error is provided | Few errors are reported<br>Content is read only once and in order, no tree (except with the tinyxml2 layer)<br>No custom entities, no writing |
| [pugixml](https://github.com/zeux/pugixml) | Fast (325 to 617 MB/s with mixed content)<br>Tree which can be modified, XPath, writing<br>UTF-16 and UTF-32 | Whole content in memory, plus 1.1 to 4.8 times its size<br>Some errors are not reported (attribute twice, 2 roots) |
| [tinyxml2](https://github.com/leethomason/tinyxml2) | Simple interface, tree which can be modified, writing<br>1 file and 1 header | Slow (114 to 163 MB/s with mixed content)<br>Whole content in memory, plus 1.3 to 8.5 times its size<br>Text after a CDATA section must be read separately |
| [expat](https://github.com/libexpat/libexpat) | Reports all the tested errors<br>Low memory, content in several chunks<br>Custom entities, several encodings | Slow (84 to 138 MB/s with mixed content)<br>Callbacks: the caller must keep the context<br>Big (158 KB) |
| [libxml2](https://github.com/GNOME/libxml2) | Reports all the tested errors, most complete: validation, XPath, HTML<br>Tree, events or reader, content in several chunks | Slowest (56 to 78 MB/s with mixed content)<br>Most memory with a tree (1.9 to 20.9 times the size of the content)<br>Biggest (216 KB, with only the parser) |

JSON:

| Library | Pros | Cons |
|---|---|---|
| **tfsjson** | No allocation, the content can be provided in several chunks: it does not need to be whole in memory<br>Fastest with most of the tested contents (1288 to 1498 MB/s with mixed content), and by far when only a part of the content is needed<br>Small (20 KB), C89, 1 file and 1 header<br>What is before an error is provided | Slower than simdjson with a mixed content of 1 KB if the processor has AVX-512 (simdjson is 6% faster), same speed as simdjson and yyjson with small objects<br>With ARM64 processors, slower than yyjson (in place) with small objects (yyjson is 9% faster) and with mixed content up to 100 KB (3 to 5%)<br>Few errors are reported<br>Content is read only once and in order, no tree<br>No writing |
| [simdjson](https://github.com/simdjson/simdjson) | Fast (1091 to 1525 MB/s with mixed content), fastest with a content of 1 KB if the processor has AVX-512, among the fastest with small objects<br>Reports errors, in the part which is read | Biggest (544 KB), C++ only<br>Whole content in memory, plus 5.7 times its size, and it must be followed by 64 bytes |
| [yyjson](https://github.com/ibireme/yyjson) | Fast (576 to 1355 MB/s with mixed content, 702 to 1405 MB/s if it is decoded in place), without SIMD code, among the fastest with small objects, fastest with them and with small contents on ARM64 processors<br>C89, 1 file and 1 header<br>Reports errors, tree, writing | Big (105 KB)<br>Whole content in memory, plus 3.7 times its size (2.7 times if it is decoded in place) |
| [RapidJSON](https://github.com/Tencent/rapidjson) | Tree (DOM, 420 to 655 MB/s with mixed content) or events (SAX, 652 to 806 MB/s), faster if it is decoded in place (621 to 1113 and 881 to 1317 MB/s)<br>Among the fastest with long texts if they are decoded in place<br>Events are without allocation of the content<br>Reports errors, writing | C++ only<br>Whole content in memory, plus 1.0 to 3.4 times its size with a tree<br>Crashes with a very deep content, except with an option<br>No release since 2016 |
| [cJSON](https://github.com/DaveGamble/cJSON) | Smallest (6.6 KB), C89, 1 file and 1 header<br>Simple interface, tree which can be modified, writing | Slower (145 to 269 MB/s with mixed content)<br>Whole content in memory, plus 1.1 to 7.4 times its size<br>Text after the end is not reported |
| [jsmn](https://github.com/zserge/jsmn) | Small, 1 header, C<br>No allocation by the library itself | Strings and numbers are not decoded<br>Slow (172 to 199 MB/s with mixed content)<br>An array of all the values must be provided (up to 2 times the size of the content)<br>Very slow with a very deep content<br>No commit since 2021 |
| [nlohmann/json](https://github.com/nlohmann/json) | Most convenient interface in C++<br>Reports errors, tree which can be modified, writing, binary formats | Slowest (59 to 82 MB/s with mixed content)<br>Whole content in memory, plus 1.1 to 3.3 times its size<br>C++ only |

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

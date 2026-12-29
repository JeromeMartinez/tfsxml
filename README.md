# tfsxml

Tiny Fast Streamable XML parser

- **Tiny**: 1 C file and 1 header, C89, no allocation, no dependency
  (`memchr()` from the C library is used for speed, `TFSXML_NO_LIBC` removes it)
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
content is not checked. `TFSJSON_NO_LIBC` removes the use of the C library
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
- a skip is limited to 2^19 levels when data is provided in several chunks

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

## License

MIT, see [License.txt](License.txt).

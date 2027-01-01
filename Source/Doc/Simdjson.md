# simdjson compatibility layer

`Source/tfsjson/tfsjson_simdjson.h` and `Source/tfsjson/tfsjson_simdjson.cpp`
provide the On-Demand API of [simdjson](https://github.com/simdjson/simdjson)
5.6.0, implemented with tfsjson: same classes and methods in the `simdjson`
namespace, same values, same conversions, same checks of what is read.

A program reading JSON with the On-Demand API of simdjson can use tfsjson
instead, without changing its code:
- the compiled code is a lot smaller: 34 KB instead of 544 KB with x86-64, 31 KB
  instead of 165 KB with ARM64, 44 KB instead of 203 KB with WebAssembly
- the time does not depend on the count of bytes after the requested values, and
  there is no index of the whole content in memory
- no padding is needed after the content

Speed in comparison with simdjson, with the same program for both (see the
[benchmark](../../README.md#benchmark) for the contents and the speeds):

| Processor | Mixed, 1 KB to 10 MB | Long texts | Numbers | Small objects | Find |
|---|---:|---:|---:|---:|---:|
| ARM64, Neoverse-V3 | +36% to +44% | +84% | +20% | +25% | +144% |
| ARM64, Neoverse-N2 | +6% to +13% | +73% | +4% | +10% | +147% |
| WebAssembly, Intel Xeon at 2.8 GHz | +70% to +85% | +259% | +63% | +50% | +418% |
| x86-64, AMD EPYC 7763 (Zen 3, no AVX-512) | -4% to +1% | +99% | -12% | -18% | +103% |
| x86-64, AMD EPYC 9V74 (Zen 4) | -17% to -14% | +86% | -12% | -31% | +53% |
| x86-64, AMD EPYC 9V45 (Zen 5) | -21% to -18% | +81% | 0% | -37% | +47% |
| x86-64, Intel Xeon at 2.8 GHz | -7% to -1% | +81% | +20% | -11% | +106% |
| x86-64, Intel Xeon 8573C | -19% to -12% | +45% | +9% | -25% | +22% |
| x86-64, Intel Xeon 6975P-C | -21% to -13% | +47% | +10% | -25% | +25% |

simdjson first finds the structure of the whole content, with AVX-512 if the
processor has it, and is then the fastest one with small values on x86-64. The
layer is faster with ARM64, with WebAssembly, with long texts, and if only a part
of the content is needed.

## Usage

- Add `Source/tfsjson/tfsjson.c` and `Source/tfsjson/tfsjson_simdjson.cpp`
  (C++11) to the project, or link the `tfsjson_simdjson` library (CMake target,
  `libtfsjson_simdjson` with GNU autotools, `tfsjson_simdjson` Visual Studio
  project) and the `tfsjson` library. The library and the programs can be built
  with different versions of the C++ standard.
- Include `tfsjson/tfsjson_simdjson.h` instead of `simdjson.h`.
- `TFSJSON_SIMDJSON` is defined, `SIMDJSON_VERSION` (and major, minor, revision)
  are the ones of the emulated version (5.6.0).
- `TFSJSON_SIMDJSON_NAMESPACE` changes the namespace (default `simdjson`), for
  using the original simdjson in the same program (this is how the tests
  compare both). If a file includes both, `simdjson.h` must be the first one.

```cpp
#include "tfsjson/tfsjson_simdjson.h"
using namespace simdjson;

ondemand::parser parser;
ondemand::document doc;
if (parser.iterate(data, size, size).get(doc))
    return;
for (ondemand::object book : doc["books"]) {
    std::string_view title;
    uint64_t pages;
    if (!book["title"].get(title) && !book["pages"].get(pages))
        std::cout << title << ' ' << pages << '\n';
}
```

## Provided API

- `ondemand::parser`: `iterate()`, `iterate_many()`, `visit()`, `capacity()`,
  `max_capacity()`, `set_max_capacity()`, `max_depth()`, `allocate()`,
  `set_allocator()`, `get_allocator()`, `unescape()`, `unescape_wobbly()`,
  `get_parser()`, `release_parser()`
- `ondemand::document`, `document_reference`, `value`, and the results having one
  of them
  - `get_double()`, `get_float()`, `get_int64()`, `get_uint64()` and the same
    for 8, 16 and 32 bits, `get_double_in_string()` and same for the other
    types, `get_number()`, `get_number_type()`, `is_integer()`,
    `is_negative()`, `get_string()`, `get_wobbly_string()`,
    `get_raw_json_string()`, `get_bool()`, `is_null()`, `type()`, `is_scalar()`,
    `is_string()`, `raw_json()`, `raw_json_token()`
  - `get_array()`, `get_object()`, `count_elements()`, `count_fields()`, `at()`,
    `find_field()`, `find_field_unordered()`, `operator[]`, `at_pointer()`,
    `at_path()`, `for_each_at_path_with_wildcard()`
  - `get<T>()`, `get(T&)`, conversions with exceptions, `tag_invoke()`
    (deserialization of the types of the program, containers, `std::optional`,
    smart pointers: C++20)
  - `current_location()`, `current_depth()`, `visit()`, and for a document
    `get_value()`, `rewind()`, `validate()`, `at_end()`, `is_alive()`
- `ondemand::array` and `object`: loops, `reset()`, `is_empty()`, `raw_json()`
  and the functions above, `object::for_each()` with `key_selector` (C++20),
  `get_current_position()`, `revert_position()`
- `ondemand::field`: `key()`, `unescaped_key()`, `escaped_key()`, `value()`...,
  `ondemand::raw_json_string`, `ondemand::number`
- `ondemand::document_stream` with all the formats of `stream_format`
- `simdjson_result`, `simdjson_error`, `error_code` (same values as simdjson),
  `error_message()`, `padded_string`, `padded_string_view`,
  `padded_string_builder`, `padded_input`, `padded_memory_map`, `pad()`,
  `slice_at()`, `minify()`, `strip_comments()`, `validate_utf8()`,
  `to_json_string()`, `operator<<`, `operator""_padded`, ranges (C++20)
- Macros of simdjson used by programs (`SIMDJSON_TRY`, `SIMDJSON_EXCEPTIONS`,
  `SIMDJSON_PADDING`...), `get_active_implementation()`,
  `get_available_implementations()`

Not provided (a program using them does not compile): DOM API
(`simdjson::dom`), creation of JSON (`builder`), static reflection, JSON parsed at
compile time, `key_selector::describe()` and `match_raw()`, and the options for
accepting other contents than JSON (`SIMDJSON_ENABLE_NAN_INF`,
`SIMDJSON_ALLOW_TRAILING_COMMAS`, `SIMDJSON_EXPERIMENTAL_ALLOW_INCOMPLETE_JSON`).

## Behavior

What a program gets with a valid content is the same as with simdjson: values,
types, errors for a wrong type or for a number which is out of range, unknown
fields, texts of `raw_json()`.

As with simdjson, only what is read is checked: a string is checked (UTF-8,
control characters, escape sequences) when it is requested, a number when it is
converted. `document::validate()` checks the whole content.

Differences:
- No padding is needed, so `INSUFFICIENT_PADDING` is never returned, and a byte
  which is after the content is never read.
- simdjson reads the whole content in `iterate()`, so an invalid UTF-8 character, a
  control character in a string or a string without end are errors of `iterate()`
  even if they are in a value which is not used. Here, only the requested strings
  are checked.
- After an error in the format of the content, nothing more can be read with both
  libraries. The error code may not be the same, as the error is not found
  the same way.
- Arrays and objects can be read in any order and several times, this is not an
  error: reading again an array or object restarts from its first element, `at()`
  does not need `reset()`. With simdjson this is either an error or undefined, and
  some malformed contents make simdjson 5.6.0 crash with `operator[]`, which is not
  the case here.
- At most 1023 levels can be entered (`DEPTH_ERROR`), the maximum depth set by
  the program is used only by `validate()` and `visit()`.
- Content of at most 4 GiB (as with simdjson), a document of a stream has at most
  `batch_size` bytes.
- Streams: a last document which is not complete is not provided, its size is given
  by `truncated_bytes()`.
- A string just after a number or a literal without comma (`[0"a"]`) is an error,
  simdjson considers both as a single value which is not valid. A number with a
  useless zero (`01`) has no type.
- `get_number()` reads the value (the next call is for another value), it does not
  move with simdjson.
- A document which is only a number or a string has the same rules as any other
  value. simdjson limits its length, 21 characters for the functions reading an
  integer and 1082 for the ones reading a floating-point number: a longer number
  cannot be read, and `NUMBER_ERROR` is returned instead of `INCORRECT_TYPE` for a
  longer string.
- Texts of `error_message()` are not the same.

Memory: a parser allocates memory only when the first string of a content is
requested (2 times the size of the content, only the pages where the requested
strings are copied are really used). A string is valid until the next content, as
with simdjson.

## Several threads

Same rules as simdjson: a parser and its documents are used by a single thread at
the same time. No thread is created by `iterate_many()`. `slice_at()` cuts a
stream in parts for several threads.

## Implementation

A value has only its position and a pointer on the parser, so it is passed in
processor registers. The functions of tfsjson are called directly when values are
read in the order of the content. The other cases (array or object left before its
end, field searched after the end of the object, document read again) are found by
comparing positions, and tfsjson is then moved.

Short strings are checked and copied with a few SIMD instructions at once, longer
ones by blocks of 32 or 64 bytes (AVX2 if the processor has it, NEON, SIMD of
WebAssembly), strings with escape sequences byte by byte where the escape
sequences are. Usual numbers are converted by tfsjson, the rules of JSON and the
limits of the types are then checked, or the C library is called.

Same options as tfsjson for not using SIMD instructions (`TFSJSON_NO_AVX2`,
`TFSJSON_NO_SSE2`, `TFSJSON_NO_NEON`, `TFSJSON_NO_WORD`). If tfsjson is built with
`TFSJSON_NO_LIBC`, the last digits of a floating-point number of more than 15 digits
may be different.

## Tests

See the [regression test protocol](RegressionTest.md): unit tests of the API,
hashes of the results on the test files (`Json` directory of
[tfsxml-RegressionTestingFiles](https://github.com/MediaArea/tfsxml-RegressionTestingFiles)),
random contents (valid and malformed) and time complexity. With simdjson 5.6.0 the
same program also compares the results of both, as well as the differential
fuzzing.

Results when the layer was written:
- test files, random contents (4 million) and differential fuzzing: no
  difference with simdjson except the ones above
- tests of the On-Demand API of simdjson 5.6.0, built with the layer instead of
  simdjson (C++17): 42 programs of 49 without failure, all the failures of the
  others are due to the differences above
- GCC, Clang, MSVC and clang-cl, C++11 to C++23, x86-64, x86, ARM64 and
  WebAssembly

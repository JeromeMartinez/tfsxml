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
 * Comparison of the simdjson compatibility layer with simdjson
 *
 * TFSJSON_SIMDJSON_REFERENCE: simdjson (simdjson.h from the simdjson project,
 * C++17) is available, the compatibility layer must then use another namespace
 * (TFSJSON_SIMDJSON_NAMESPACE).
 */

#ifndef REGRESSIONTEST_SIMDJSON_H
#define REGRESSIONTEST_SIMDJSON_H

#ifdef TFSJSON_SIMDJSON_REFERENCE
    #include "simdjson.h"
    #ifndef TFSJSON_SIMDJSON_NAMESPACE
        #define TFSJSON_SIMDJSON_NAMESPACE tfsjson_simdjson
    #endif
#endif
#include "tfsjson/tfsjson_simdjson.h"
#define DUMP_SIMDJSON TFSJSON_SIMDJSON_NAMESPACE
#define DUMP_NAMESPACE dump_compat
#include "RegressionTest/RegressionTest_Simdjson_Dump.h"
#undef DUMP_SIMDJSON
#undef DUMP_NAMESPACE
#ifdef TFSJSON_SIMDJSON_REFERENCE
    #define DUMP_SIMDJSON simdjson
    #define DUMP_NAMESPACE dump_reference
    #include "RegressionTest/RegressionTest_Simdjson_Dump.h"
#endif
#include <algorithm>

namespace regressiontest_simdjson
{

const unsigned mode_count = dump_compat::all_modes + dump_compat::random_modes;

/* Content followed by the count of bytes needed by simdjson, and content with the exact size (the sanitizers then detect a read outside of it) */
struct content {
    const size_t      size;
    const std::string padded;
    char* const       exact;

    content(const std::string& data) : size(data.size()), padded(data + std::string(64, ' ')), exact(new char[data.size()])
    {
        std::copy(data.begin(), data.end(), exact);
    }
    ~content() { delete[] exact; }
    content(const content&) = delete;
    content& operator=(const content&) = delete;
};

inline size_t first_difference(const std::string& a, const std::string& b)
{
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) {
        i++;
    }
    return i;
}

/* Line of a position, or 0 if there is no position */
inline size_t line_of(const std::string& s, size_t position)
{
    return position == std::string::npos ? 0 : 1 + (size_t)std::count(s.begin(), s.begin() + (std::ptrdiff_t)position, '\n');
}

inline std::string difference(const std::string& what, const std::string& expected, const std::string& result)
{
    const size_t i = first_difference(expected, result), start = i > 300 ? i - 300 : 0;
    return what + "\n#### expected\n" + expected.substr(start, i - start + 200) + "\n#### result\n" + result.substr(start, i - start + 200) + "\n";
}

/* The results must not depend on what can be read after the content. Return the difference, or an empty string */
inline std::string compare_sizes(const std::string& data)
{
    const content c(data);
    std::string expected_others, others;
    const bool is_valid = !dump_compat::check(c.padded.data(), c.size, c.padded.size(), expected_others);
    if (is_valid != !dump_compat::check(c.exact, c.size, c.size, others) || expected_others != others) {
        return difference("visit() or JSON pointers, with and without bytes after the content", expected_others, others);
    }
    for (unsigned mode = 0; mode < mode_count; mode++) {
        const std::string expected = dump_compat::dump(c.padded.data(), c.size, c.padded.size(), mode, is_valid);
        const std::string result = dump_compat::dump(c.exact, c.size, c.size, mode, is_valid);
        if (expected != result) {
            return difference("mode " + std::to_string(mode) + ", with and without bytes after the content", expected, result);
        }
    }
    return std::string();
}

#ifdef TFSJSON_SIMDJSON_REFERENCE
/* If the content is valid all the results must be the same.
 * Else both must find an error, with the same values before. simdjson finds some errors (strings, missing end) before the first value, the compatibility
 * layer when the value is read, and the error codes may be different. Return the difference, or an empty string */
inline std::string compare_reference(const std::string& data)
{
    const content c(data);
    std::string expected, result;
    const int expected_error = dump_reference::check(c.padded.data(), c.size, c.padded.size(), expected);
    const int error = dump_compat::check(c.exact, c.size, c.size, result);
    if (!expected_error != !error) {
        return difference("validate(): " + std::to_string(expected_error) + " / " + std::to_string(error), expected, result);
    }
    if (error) {
        /* Events before the error, the ones of an error are not always the same */
        expected.resize((std::min)(expected.size(), expected.find(" visit=!!")));
        result.resize((std::min)(result.size(), result.find(" visit=!!")));
        const size_t size = (std::min)(expected.size(), result.size());
        expected.resize(size);
        result.resize(size);
    }
    if (expected != result) {
        return difference("visit() or JSON pointers", expected, result);
    }

    for (unsigned mode = 0; mode < mode_count; mode++) {
        expected = dump_reference::dump(c.padded.data(), c.size, c.padded.size(), mode, !error);
        result = dump_compat::dump(c.exact, c.size, c.size, mode, !error);
        if (expected == result) {
            continue;
        }
        const size_t line = line_of(expected, first_difference(expected, result));
        const size_t expected_line = line_of(expected, expected.find("=!!")), error_line = line_of(result, result.find("=!!"));
        if (!error ||                                                                       /* The content is valid */
            (!error_line && (mode < dump_compat::all_modes || !expected_line)) ||           /* Error not found although all the values are read */
            ((!expected_line || line < expected_line) && (!error_line || line < error_line)) || /* Different before the first error */
            (error_line && expected_line && error_line + 1 < expected_line)) {                                     /* Error found too early */
            return difference("mode " + std::to_string(mode), expected, result);
        }
    }
    return std::string();
}
#endif

} /* namespace */

#endif

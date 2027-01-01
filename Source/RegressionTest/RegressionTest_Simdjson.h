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
    #define SIMDJSON_DEVELOPMENT_CHECKS 0 /* Else values can not be read again with simdjson when the program is built without optimization */
    #include "simdjson.h"
    #ifndef TFSJSON_SIMDJSON_NAMESPACE
        #define TFSJSON_SIMDJSON_NAMESPACE tfsjson_simdjson
    #endif
#endif
#include "tfsjson/tfsjson_simdjson.h"
#define TEST_SIMDJSON TFSJSON_SIMDJSON_NAMESPACE
#define TEST_NAMESPACE compat
#include "RegressionTest/RegressionTest_Simdjson_Dump.h"
#include "RegressionTest/RegressionTest_Simdjson_Api.h"
#undef TEST_SIMDJSON
#undef TEST_NAMESPACE
#ifdef TFSJSON_SIMDJSON_REFERENCE
    #define TEST_SIMDJSON simdjson
    #define TEST_NAMESPACE reference
    #define TEST_IS_REFERENCE
    #include "RegressionTest/RegressionTest_Simdjson_Dump.h"
    #include "RegressionTest/RegressionTest_Simdjson_Api.h"
#endif
#include <algorithm>

namespace regressiontest_simdjson
{

const unsigned mode_count = compat::all_modes + compat::random_modes;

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

/* Content which can be copied in a C++ program */
inline std::string escape(const std::string& data)
{
    std::string out;
    for (size_t i = 0; i < data.size(); i++) {
        const unsigned char c = (unsigned char)data[i];
        if (c < 0x20 || c >= 0x7F || c == '"' || c == '\\') {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\%03o", c);
            out += buf;
        }
        else {
            out += (char)c;
        }
    }
    return out;
}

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
    std::string expected, result;
    const int expected_error = compat::check(c.padded.data(), c.size, c.padded.size(), expected);
    const int error = compat::check(c.exact, c.size, c.size, result);
    if (expected_error != error || expected != result) {
        return difference("visit() or JSON pointers, with and without bytes after the content", expected, result);
    }
    expected = compat::dump_tools(data, !error, 64);
    result = compat::dump_tools(data, !error, 0);
    if (expected != result) {
        return difference("streams, with and without bytes after the content", expected, result);
    }
    for (unsigned mode = 0; mode < mode_count; mode++) {
        expected = compat::dump(c.padded.data(), c.size, c.padded.size(), mode, true);
        result = compat::dump(c.exact, c.size, c.size, mode, true);
        if (expected != result) {
            return difference("mode " + std::to_string(mode) + ", with and without bytes after the content", expected, result);
        }
    }
    return std::string();
}

#ifdef TFSJSON_SIMDJSON_REFERENCE
/* A string without comma between it and the previous number or literal: for simdjson it is a part of this number or literal, which is malformed */
inline bool is_string_after_scalar(const std::string& s)
{
    bool is_in_string = false;
    for (size_t i = 0; i < s.size(); i++) {
        if (is_in_string && s[i] == '\\') {
            i++;
        }
        else if (s[i] == '"') {
            if (!is_in_string && i && std::string(" \t\r\n,:[]{}\"").find(s[i - 1]) == std::string::npos) {
                return true;
            }
            is_in_string = !is_in_string;
        }
    }
    return false;
}

/* Is there a number of more than 1082 characters which is not in an array or object? simdjson does not read it */
inline bool has_long_number(const std::string& s)
{
    size_t depth = 0, count = 0;
    bool is_in_string = false;
    for (size_t i = 0; i < s.size() && count <= 1082; i++) {
        count = !is_in_string && !depth && std::string("+-.0123456789eE").find(s[i]) != std::string::npos ? count + 1 : 0;
        if (is_in_string && s[i] == '\\') {
            i++;
        }
        else if (s[i] == '"') {
            is_in_string = !is_in_string;
        }
        else if (!is_in_string) {
            depth += s[i] == '[' || s[i] == '{';
            depth -= depth && (s[i] == ']' || s[i] == '}');
        }
    }
    return count > 1082;
}

/* If the content is valid all the results must be the same.
 * Else both must find an error, with the same values before if everything is read. simdjson finds some errors (strings, missing end) before the first value,
 * the compatibility layer when the value is read, and the error codes may be different. Return the difference, or an empty string */
inline std::string compare_reference(const std::string& data)
{
    const content c(data);
    std::string expected, result;
    if (has_long_number(data)) {
        return std::string();
    }
    const int expected_error = reference::check(c.padded.data(), c.size, c.padded.size(), expected);
    const int error = compat::check(c.exact, c.size, c.size, result);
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
    expected = reference::dump_tools(data, !error, 64);
    result = compat::dump_tools(data, !error, 64);
    if (expected != result) {
        return difference("minify(), strip_comments(), validate_utf8() or streams", expected, result);
    }
    if (error && (is_string_after_scalar(data) || data.find_first_of("\x0C\x1A") != std::string::npos)) {
        return std::string(); /* These 2 characters are also separators for simdjson */
    }

    for (unsigned mode = 0; mode < mode_count; mode++) {
        expected = reference::dump(c.padded.data(), c.size, c.padded.size(), mode, !error);
        result = compat::dump(c.exact, c.size, c.size, mode, !error);
        if (expected == result) {
            continue;
        }
        const size_t line = line_of(expected, first_difference(expected, result));
        const size_t error_line = line_of(result, result.find("=!!"));
        const bool is_accepted = error && (mode < compat::all_modes ? error_line && (std::min)(error_line, line_of(expected, expected.find("=!!")) - 1) <= line + 1
                                                                         : (std::max)(line_of(expected, expected.rfind("=!!")), line_of(result, result.rfind("=!!"))) >= line);
        if (!is_accepted) {
            return difference("mode " + std::to_string(mode), expected, result);
        }
    }
    return std::string();
}
#endif

} /* namespace */

#endif

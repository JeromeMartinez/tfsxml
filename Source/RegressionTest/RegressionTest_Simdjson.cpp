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
 * Regression test of the simdjson compatibility layer
 *
 * Usage: RegressionTest_Simdjson [options] files or directories
 * The unit tests of the API are run, then the files (JSON, except .txt and .md
 * files) and random contents, valid or malformed, are read with the functions
 * of the API in several ways (see RegressionTest_Simdjson_Dump.h). The results
 * must not depend on what can be read after the content, and for each directory
 * having a file Simdjson.txt their hashes must be the ones of this file.
 * --update         Simdjson.txt is written in each directory
 * --reference      all the tests are also done with simdjson, the results must
 *                  be the same (build with TFSJSON_SIMDJSON_REFERENCE)
 * --dump           the results of the files are printed
 * --random=N,SEED  count of random contents (default 1000), and start of the
 *                  random numbers (default 1)
 * --no-time        the time complexity is not checked
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest/RegressionTest_Simdjson.h"
#include "RegressionTest/RegressionTest_Files.h"
#include <cstdlib>
#include <ctime>
#include <random>

using namespace regressiontest_simdjson;
using namespace regressiontest_files;

namespace {

/* Difference between the results, or an empty string */
std::string check_content(const std::string& data, bool is_reference)
{
    std::string result = compare_sizes(data);
#ifdef TFSJSON_SIMDJSON_REFERENCE
    if (result.empty() && is_reference) {
        result = compare_reference(data);
    }
#else
    (void)is_reference;
#endif
    return result;
}

std::string dump_all(const std::string& data)
{
    const content c(data);
    std::string out;
    const int error = compat::check(c.exact, c.size, c.size, out);
    out = "#### validate() " + std::to_string(error) + ", visit() and JSON pointers\n" + out;
    for (unsigned mode = 0; mode < mode_count; mode++) {
        out += "#### mode " + std::to_string(mode) + '\n' + compat::dump(c.exact, c.size, c.size, mode, true);
    }
    return out + "#### minify(), strip_comments(), validate_utf8() and streams\n" + compat::dump_tools(data, !error, 0);
}

/* With TFSJSON_NO_LIBC, the last digits may be different if a number has more than 15 digits */
bool is_exact(const std::string& data)
{
#ifdef TFSJSON_NO_LIBC
    unsigned digits = 0;
    for (size_t i = 0; i < data.size() && digits <= 15; i++) {
        digits = data[i] >= '0' && data[i] <= '9' ? digits + 1 : data[i] == '.' ? digits : 0;
    }
    return digits <= 15;
#else
    (void)data;
    return true;
#endif
}

/* FNV-1a */
std::string hash(const std::string& s)
{
    uint32_t h = 2166136261U;
    for (size_t i = 0; i < s.size(); i++) {
        h = (h ^ (unsigned char)s[i]) * 16777619U;
    }
    char buf[16];
    snprintf(buf, sizeof(buf), "%08X", (unsigned)h);
    return buf;
}

/* Random contents, they are always the same ones for a seed */
class generator
{
public:
    generator(uint32_t seed) : random(seed) {}

    std::string content(bool is_malformed)
    {
        out.clear();
        style = choice(3);
        if (!choice(20)) {
            out += "\xEF\xBB\xBF";
        }
        spaces();
        value(0);
        spaces();
        if (!choice(3)) {
            out.append(choice(80), ' '); /* End of the values far from the end of the content */
        }
        for (unsigned i = is_malformed ? 1 + choice(3) : 0; i && !out.empty(); i--) {
            static const char characters[] = "{}[],:\"\\ \n01-.eEtfnu\x01\xC3\xA9\xFF\x00x'/*";
            static const char* const comments[] = { "//", "/*", "*/", "// \"\n", "/* , */", "/**/", "//\r", ",//,\n" };
            const unsigned position = choice((unsigned)out.size());
            switch (choice(7)) {
            case 0: out.erase(position, 1); break;
            case 1: out.insert(position, 1, characters[choice(sizeof(characters))]); break;
            case 2: out[position] = characters[choice(sizeof(characters))]; break;
            case 3: out.resize(position); break;
            case 4: out.erase(position, choice(10)); break;
            case 5: out.insert(position, comments[choice(8)]); break;
            default: {
                const unsigned from = choice((unsigned)out.size());
                out.insert(position, std::string(out, from, choice(10)));
            }
            }
        }
        return out;
    }

private:
    std::mt19937 random;
    std::string  out;
    unsigned     style; /* No space, some of them, or many */

    unsigned choice(unsigned count) { return (unsigned)(random() % count); }
    void add(const char* const* list, unsigned count) { out += list[choice(count)]; }

    void spaces()
    {
        static const char* const list[] = { " ", "\n", "\r\n", "\t", "  ", "\n    ", "                  ", "\n\t\t\t" };
        if (style == 1 && !choice(3)) {
            out += ' ';
        }
        if (style == 2 && !choice(2)) {
            add(list, 8);
        }
    }
    void text()
    {
        static const char* const list[] = { "\\n", "\\\"", "\\\\", "\\/", "\\u0041", "\\u00e9", "\\u20AC", "\\uD83D\\uDE00", "\\uD800", "\\uDC00", "\xC3\xA9", "\xE2\x82\xAC", "\xF0\x9F\x98\x80",
            "\\t", "\\b", "\\f", "\\r", "\\u0000", "\x7F", "'", "{", "}", "[", "]", ",", ":", "//", " ", "\\uD800\\u0041", "\\uD83D\\uD83D\\uDE00" };
        const unsigned limits[] = { 12, 12, 12, 12, 12, 12, 12, 12, 12, 45, 45, 200 };
        const unsigned count = choice(limits[choice(12)]), kind = choice(4);
        for (unsigned i = 0; i < count; i++) {
            if ((!kind && !choice(6)) || (kind == 1 && !choice(30))) {
                add(list, 30);
            }
            else {
                out += (char)('a' + choice(26));
            }
        }
    }
    void digits(unsigned count)
    {
        while (count--) {
            out += (char)('0' + choice(10));
        }
    }
    void number()
    {
        if (!choice(12)) {
            /* Limits of the types and of their conversions */
            static const char* const list[] = { "127", "128", "-128", "-129", "255", "256", "32767", "32768", "-32768", "-32769", "65535", "65536", "2147483647", "2147483648", "-2147483648", "-2147483649",
                "4294967295", "4294967296", "999999999999999999", "1000000000000000000", "9223372036854775807", "9223372036854775808", "-9223372036854775808", "-9223372036854775809",
                "9999999999999999999", "10000000000000000000", "18446744073709551615", "18446744073709551616", "-18446744073709551615", "99999999999999999999", "100000000000000000000", "-0", "-0.0",
                "1.7976931348623157e308", "1.7976931348623158e308", "1.7976931348623159e308", "4.9406564584124654e-324", "2.4703282292062328e-324", "2.4703282292062327e-324", "2.2250738585072011e-308",
                "3.4028234663852886e38", "3.4028235677973366e38", "340282356779733661637539395458142568447.9", "340282356779733661637539395458142568448", "1.4012984643248171e-45",
                "7.0064923216240853546186479164495806564013097093825788587853e-46", "7.0064923216240853546186479164495806564013097093825788587854e-46", "1.000000059604644775390625",
                "1.0000000596046447753906250000000000000000001", "1.0000000596046447753906249999999999999999999", "16777217", "16777219", "9007199254740993", "9007199254740992.99999999999999999999",
                "9007199254740993.00000000000000000001", "0.1e1", "1E400", "1e-400", "0e99999999999999999999", "0.000000000000000000000000000000000000000000000001" };
            add(list, sizeof(list) / sizeof(*list));
            return;
        }
        if (!choice(4)) {
            out += '-';
        }
        if (!choice(100)) {
            /* Integer near the limit of double */
            out += (char)('1' + choice(9));
            digits(300 + choice(12));
            return;
        }
        if (!choice(8)) {
            out += '0';
        }
        else {
            out += (char)('1' + choice(9));
            digits(choice(choice(4) ? 6 : 24));
        }
        if (!choice(3)) {
            out += '.';
            digits(1 + choice(choice(4) ? 4 : 20));
        }
        if (!choice(10)) {
            static const char* const list[] = { "e", "E", "e-", "E+" };
            add(list, 4);
            digits(1 + choice(3));
        }
    }
    void string(bool is_number)
    {
        out += '"';
        if (is_number) {
            number();
        }
        else {
            text();
        }
        out += '"';
    }
    void value(unsigned depth)
    {
        static const char* const names[] = { "\"a\"", "\"b\"", "\"c\"", "\"id\"", "\"name\"", "\"value\"", "\"\\u0061\"", "\"longer name than the others\"", "\"\"", "\"x/y\"", "\"~\"" };
        static const char* const literals[] = { "true", "false", "null", "null" };
        const unsigned kind = !depth && choice(8) ? 6 + choice(4) : choice(depth > 5 ? 6 : 10);
        if (kind < 2) {
            number();
        }
        else if (kind < 4) {
            string(!choice(12));
        }
        else if (kind < 6) {
            add(literals, 4);
        }
        else {
            const bool is_object = kind > 7;
            out += is_object ? '{' : '[';
            spaces();
            for (unsigned i = choice(6); i; i--) {
                if (is_object) {
                    if (choice(8)) {
                        add(names, 11);
                    }
                    else {
                        string(false);
                    }
                    spaces();
                    out += ':';
                    spaces();
                }
                value(depth + 1);
                spaces();
                if (i != 1) {
                    out += ',';
                    spaces();
                }
            }
            out += is_object ? '}' : ']';
        }
    }
};

/* Time complexity: contents made of a repeated pattern, the time must increase as the size does (see RegressionTest_Time.c).
 * "#" in the pattern is replaced by a number, different for each one */
const struct time_pattern {
    const char* name;
    const char* begin;
    const char* repeated;
    const char* end;
} time_patterns[] = {
    { "numbers",                        "[", "1,", "1]" },
    { "fields",                         "{", "\"a#\":1,", "\"b\":1}" },
    { "objects",                        "[", "{\"a\":1},", "{}]" },
    { "arrays",                         "[", "[1,[2]],", "[]]" },
    { "strings",                        "[", "\"a\",", "1]" },
    { "strings to decode",              "[", "\"\\n\",", "1]" },
    { "long string",                    "[\"", "a", "\"]" },
    { "long string to decode",          "[\"", "\\n", "\"]" },
    { "long string with other characters than ASCII", "[\"", "\xC3\xA9", "\"]" },
    { "long string which is not valid", "[\"", "\xE9", "\"]" },
    { "string without end",             "[\"", "\\\"", "]" },
    { "long name",                      "{\"", "a", "\":1}" },
    { "long number",                    "[", "1", "]" },
    { "long number with decimals",      "[0.", "1", "]" },
    { "long exponent",                  "[1e", "0", "1]" },
    { "whitespaces",                    "[", " ", "1]" },
    { "whitespaces between the values", "[", "1 \n  ,\t", "1]" },
    { "brackets",                       "", "[", "" },
    { "commas",                         "[", ",", "1]" },
    { "literals which are not valid",   "[", "x,", "1]" },
    { "strings without comma",          "[", "\"\"", "]" },
    { "documents",                      "", "{\"a\":1}\n", "" }
};

size_t time_sink;

struct time_visitor {
    typedef TFSJSON_SIMDJSON_NAMESPACE::error_code error_code;
    error_code on_object_start() { time_sink++; return TFSJSON_SIMDJSON_NAMESPACE::SUCCESS; }
    error_code on_object_end(uint32_t n) { time_sink += n; return TFSJSON_SIMDJSON_NAMESPACE::SUCCESS; }
    error_code on_array_start() { return on_object_start(); }
    error_code on_array_end(uint32_t n) { return on_object_end(n); }
    error_code on_key(std::string_view s) { return on_object_end((uint32_t)s.size()); }
    error_code on_string(std::string_view s) { return on_key(s); }
    error_code on_int64(int64_t, const char*) { return on_object_start(); }
    error_code on_uint64(uint64_t, const char*) { return on_object_start(); }
    error_code on_double(double, const char*) { return on_object_start(); }
    error_code on_bool(bool) { return on_object_start(); }
    error_code on_null() { return on_object_start(); }
};

/* All the values: read with functions for another type, then with the right function */
void time_read(TFSJSON_SIMDJSON_NAMESPACE::ondemand::value value)
{
    namespace ondemand = TFSJSON_SIMDJSON_NAMESPACE::ondemand;
    double number = 0;
    std::string_view s;
    ondemand::array array;
    ondemand::object object;
    time_sink += value.raw_json_token().size();
    if (!value.get_double().get(number)) {
        time_sink += number != 0;
    }
    else if (!value.get_string().get(s)) {
        time_sink += s.size();
    }
    else if (!value.get_array().get(array)) {
        for (auto item : array) {
            ondemand::value v;
            if (!item.get(v)) {
                time_read(v);
            }
        }
    }
    else if (!value.get_object().get(object)) {
        for (auto item : object) {
            ondemand::field field;
            if (!std::move(item).get(field)) {
                time_sink += field.unescaped_key().error();
                time_read(field.value());
            }
        }
    }
}

double time_measure(const std::string& data, std::vector<char>& out)
{
    namespace simdjson = TFSJSON_SIMDJSON_NAMESPACE;
    const clock_t start = clock();
    simdjson::ondemand::parser parser;
    simdjson::ondemand::document doc;
    if (!parser.iterate(data.data(), data.size(), data.size()).get(doc)) {
        simdjson::ondemand::value value;
        simdjson::ondemand::object object;
        time_visitor visitor;
        size_t size = 0;
        if (!doc.get_value().get(value)) {
            time_read(value);
        }
        doc.rewind();
        time_sink += doc.validate() + doc.visit(visitor);
        time_sink += doc.raw_json().error() + doc.count_elements().error() + doc.at_pointer("/b/0").error() + doc.at_path("$[1000000]").error();
        doc.rewind();
        if (!doc.get_object().get(object)) {
            for (unsigned i = 0; i < 100000 && !object["a" + std::to_string(i)].error(); i++) {
                time_sink++;
            }
        }
        time_sink += simdjson::minify(data.data(), data.size(), out.data(), size) + simdjson::strip_comments(data.data(), out.data(), data.size()) + simdjson::validate_utf8(data.data(), data.size());
    }
    simdjson::ondemand::document_stream stream;
    if (!parser.iterate_many(data.data(), data.size(), 2000000).get(stream)) {
        for (auto i = stream.begin(); i != stream.end(); ++i) {
            auto document = *i;
            time_sink += i.source().size() + document["a"].error();
        }
    }
    return (double)(clock() - start) / CLOCKS_PER_SEC;
}

int test_time()
{
    const double ratio_max = 10, time_floor = 0.005;
    std::vector<char> out(1200000);
    int failures = 0;
    for (size_t p = 0; p < sizeof(time_patterns) / sizeof(time_patterns[0]); p++) {
        double previous = 0;
        for (size_t size = 64 * 1024; size <= 1024 * 1024; size *= 4) {
            std::string data = time_patterns[p].begin;
            for (unsigned i = 0; data.size() < size; i++) {
                for (const char* c = time_patterns[p].repeated; *c; c++) {
                    if (*c == '#') {
                        data += std::to_string(i);
                    }
                    else {
                        data += *c;
                    }
                }
            }
            data += time_patterns[p].end;
            double current = time_measure(data, out);
            const double limit = ratio_max * (std::max)(previous, time_floor);
            for (int i = 1; i < 5 && current > limit; i++) {
                current = (std::min)(current, time_measure(data, out)); /* The machine may be busy, trying again */
            }
            if (previous > 0 && current > limit) {
                printf("FAILED: time is not linear, %s: %.1f ms for %u KiB, %.1f ms for %u KiB\n", time_patterns[p].name,
                       previous * 1000, (unsigned)(size / 4096), current * 1000, (unsigned)(size / 1024));
                fflush(stdout);
                failures++;
                break;
            }
            previous = (std::max)(current, 1e-9);
        }
    }
    printf("Time complexity tests: %s\n", failures ? "FAILED" : "OK");
    return failures;
}

} /* namespace */

int main(int argc, char* argv[])
{
    bool is_update = false, is_reference = false, is_dump = false, is_time = true;
    unsigned random_count = 1000, random_seed = 1, failed = 0;
    std::vector<std::string> arguments;
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "--update") {
            is_update = true;
        }
        else if (arg == "--reference") {
#ifdef TFSJSON_SIMDJSON_REFERENCE
            is_reference = true;
#else
            fprintf(stderr, "--reference: simdjson is not available in this build\n");
            return 1;
#endif
        }
        else if (arg == "--dump") {
            is_dump = true;
        }
        else if (!arg.compare(0, 9, "--random=")) {
            const size_t comma = arg.find(',');
            random_count = (unsigned)strtoul(arg.c_str() + 9, NULL, 10);
            random_seed = comma == std::string::npos ? 1 : (unsigned)strtoul(arg.c_str() + comma + 1, NULL, 10);
        }
        else if (arg == "--no-time") {
            is_time = false;
        }
        else if (!arg.empty() && arg[0] == '-') {
            fprintf(stderr, "Usage: %s [--update] [--reference] [--dump] [--random=COUNT,SEED] [--no-time] files or directories\n", argv[0]);
            return 1;
        }
        else {
            arguments.push_back(arg);
        }
    }

    if (!is_dump) {
        const int failures = compat::api_test().run();
        printf("API unit tests: %s\n", failures ? "FAILED" : "OK");
        failed += (unsigned)failures;
#ifdef TFSJSON_SIMDJSON_REFERENCE
        if (is_reference) {
            const int reference_failures = reference::api_test().run();
            printf("API unit tests with simdjson: %s\n", reference_failures ? "FAILED" : "OK");
            failed += (unsigned)reference_failures;
        }
#endif
    }

    unsigned files_checked = 0, files_failed = 0, hashes = 0;
    for (size_t i = 0; i < arguments.size(); i++) {
        const std::string& directory = arguments[i];
        std::vector<std::string> files;
        std::string expected, result;
        list_files(directory, files);
        const bool is_expected = read_file(directory + "/Simdjson.txt", expected) && !is_update;
        for (size_t j = 0; j < files.size(); j++) {
            std::string data;
            if (ends_with(files[j], ".txt") || ends_with(files[j], ".md")) {
                continue;
            }
            files_checked++;
            if (!read_file(files[j], data)) {
                printf("FAILED: %s can not be read\n", files[j].c_str());
                files_failed++;
                continue;
            }
            const std::string dump = dump_all(data);
            if (is_dump) {
                printf("######## %s\n%s", files[j].c_str(), dump.c_str());
            }
            const std::string difference = check_content(data, is_reference);
            if (!difference.empty()) {
                printf("FAILED: %s\n%s\n", files[j].c_str(), difference.c_str());
                files_failed++;
                continue;
            }
            std::string line = hash(dump) + ' ' + (files[j].size() > directory.size() ? files[j].substr(directory.size() + 1) : files[j]) + '\n';
            std::replace(line.begin(), line.end(), '\\', '/');
            result += line;
            if (is_expected && is_exact(data)) {
                hashes++;
                if (('\n' + expected).find('\n' + line) == std::string::npos) {
                    printf("FAILED: %s, results different from the ones of Simdjson.txt (--dump prints them)\n", files[j].c_str());
                    files_failed++;
                }
            }
        }
        if (is_update && !write_file(directory + "/Simdjson.txt", result)) {
            printf("FAILED: %s/Simdjson.txt can not be written\n", directory.c_str());
            files_failed++;
        }
    }
    if (files_checked) {
        printf("Files: %u checked (%u with their hash), %u failed\n", files_checked, hashes, files_failed);
        failed += files_failed;
    }

    if (!is_dump && !is_update) {
        unsigned random_failed = 0;
        for (unsigned i = 0; i < random_count && random_failed < 10; i++) {
            const std::string data = generator(random_seed * 1000003U + i).content(i % 2 != 0);
            const std::string difference = check_content(data, is_reference);
            if (!difference.empty()) {
                printf("FAILED: random content \"%s\"\n%s\n", escape(data).c_str(), difference.c_str());
                random_failed++;
            }
        }
        printf("Random contents: %u, %u failed\n", random_count, random_failed);
        failed += random_failed;
        if (is_time) {
            failed += (unsigned)test_time();
        }
    }
    return failed ? 1 : 0;
}

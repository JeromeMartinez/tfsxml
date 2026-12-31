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
 * Regression test of the tinyxml2 compatibility layer
 *
 * Usage: RegressionTest_TinyXml2 [options] files or directories
 * Each file (except .txt files) is parsed with the API of the compatibility
 * layer with several parsing options, the dump of the results (see
 * RegressionTest_TinyXml2.h) is compared with the content of FILE.txt.
 * Its values are also decoded with tfsxml_decode(), with the same result.
 * The use by several threads and the time complexity are then tested.
 * --update     FILE.txt is written
 * --reference  the dump is compared with the one from tinyxml2 instead of
 *              FILE.txt (build with TFSXML_TINYXML2_REFERENCE)
 * --dump       the dump is printed
 * --no-time    the time complexity is not checked
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest/RegressionTest_TinyXml2.h"
#include <algorithm>
#include <ctime>
#include <vector>
/* No thread with WebAssembly (default options) and with some versions of MinGW */
#if !(defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)) && !(defined(__GLIBCXX__) && !defined(_GLIBCXX_HAS_GTHREADS))
    #define TEST_THREADS
    #include <thread>
#endif
#ifdef _WIN32
    #include <windows.h>
#else
    #include <dirent.h>
    #include <sys/stat.h>
#endif

using namespace regressiontest_tinyxml2;

namespace {

bool read_file(const std::string& name, std::string& data)
{
    FILE* f = fopen(name.c_str(), "rb");
    if (!f) {
        return false;
    }
    char buf[65536];
    size_t size;
    data.clear();
    while ((size = fread(buf, 1, sizeof(buf), f))) {
        data.append(buf, size);
    }
    fclose(f);
    return true;
}

bool write_file(const std::string& name, const std::string& data)
{
    FILE* f = fopen(name.c_str(), "wb");
    if (!f) {
        return false;
    }
    const bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
    return fclose(f) == 0 && ok;
}

bool ends_with(const std::string& s, const char* suffix)
{
    const size_t len = strlen(suffix);
    return s.size() >= len && !s.compare(s.size() - len, len, suffix);
}

/* Files of a directory (recursive) or the file itself, sorted */
void list_files(const std::string& path, std::vector<std::string>& files)
{
#ifdef _WIN32
    WIN32_FIND_DATAA data;
    HANDLE h = FindFirstFileA((path + "\\*").c_str(), &data);
    if (h == INVALID_HANDLE_VALUE) {
        files.push_back(path);
        return;
    }
    std::vector<std::string> names;
    do {
        if (strcmp(data.cFileName, ".") && strcmp(data.cFileName, "..")) {
            names.push_back(data.cFileName);
        }
    } while (FindNextFileA(h, &data));
    FindClose(h);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i < names.size(); i++) {
        list_files(path + "\\" + names[i], files);
    }
#else
    struct stat st;
    if (stat(path.c_str(), &st) || !S_ISDIR(st.st_mode)) {
        files.push_back(path);
        return;
    }
    DIR* dir = opendir(path.c_str());
    if (!dir) {
        return;
    }
    std::vector<std::string> names;
    while (struct dirent* entry = readdir(dir)) {
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) {
            names.push_back(entry->d_name);
        }
    }
    closedir(dir);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i < names.size(); i++) {
        list_files(path + "/" + names[i], files);
    }
#endif
}

/* Dump of all modes (a dump identical to the one of the first mode is not repeated) */
std::string dump_all(const std::string& data, bool reference)
{
    std::string out, first;
    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
        std::string dump;
#ifdef TFSXML_TINYXML2_REFERENCE
        if (reference) {
            dump = dump_reference((const uint8_t*)data.data(), data.size(), modes[i]);
        }
        else
#else
        (void)reference;
#endif
        {
            dump = dump_compat((const uint8_t*)data.data(), data.size(), modes[i]);
        }
        char buf[64];
        if (i && dump == first) {
            snprintf(buf, sizeof(buf), "#### mode %u: same as mode 0\n", (unsigned)i);
            out += buf;
            continue;
        }
        snprintf(buf, sizeof(buf), "#### mode %u\n", (unsigned)i);
        out += buf;
        out += dump;
        if (!i) {
            first = dump;
        }
    }
    return out;
}

/* First different line */
void print_difference(const std::string& expected, const std::string& result)
{
    size_t pos = 0, line = 1, line_start = 0;
    while (pos < expected.size() && pos < result.size() && expected[pos] == result[pos]) {
        if (expected[pos] == '\n') {
            line++;
            line_start = pos + 1;
        }
        pos++;
    }
    const size_t end1 = expected.find('\n', line_start);
    const size_t end2 = result.find('\n', line_start);
    printf("  line %u\n  expected: %s\n  result:   %s\n", (unsigned)line,
           expected.substr(line_start, end1 == std::string::npos ? std::string::npos : end1 - line_start).c_str(),
           result.substr(line_start, end2 == std::string::npos ? std::string::npos : end2 - line_start).c_str());
}

#ifdef TEST_THREADS
/* Several threads: same rules as tinyxml2 (see Source/Doc/TinyXml2.md)
 * Only wrong results are detected, unless it is built with ThreadSanitizer (-fsanitize=thread), which detects all conflicts */
typedef TFSXML_TINYXML2_NAMESPACE::XMLDocument thread_document;
typedef TFSXML_TINYXML2_NAMESPACE::XMLNode     thread_node;
const size_t thread_count = 4;

/* Content with all kinds of decoding: directly in the memory of the document or not, line feed after the names */
std::string thread_content()
{
    std::string xml = "<?xml version='1.0'?>\n<r>\n";
    for (int i = 0; i < 400; i++) {
        const std::string n = std::to_string(i);
        xml += "<a\n b='" + n + "' c=\"&lt;" + n + "&gt;\" d\n='&#10;" + n + "\r\n'>&amp;" + n + "\n<!--\r" + n + "\n--><b\n>" + n +
               "\r\n &unknown; &#x41;</b>\n \n " + n + "</a>\n";
    }
    return xml + "</r>\n";
}

void thread_read(std::string& out, const thread_node* node)
{
    out += node->Value() + std::to_string(node->GetLineNum());
    if (node->ToElement()) {
        for (const auto* a = node->ToElement()->FirstAttribute(); a; a = a->Next()) {
            out += std::string(a->Name()) + a->Value() + std::to_string(a->GetLineNum());
        }
    }
    for (const thread_node* child = node->FirstChild(); child; child = child->NextSibling()) {
        thread_read(out, child);
    }
}

/* One element of thread_count, or all of them if first is thread_count */
std::string thread_read(const thread_document& doc, size_t first)
{
    std::string out;
    size_t i = 0;
    for (const thread_node* node = doc.RootElement()->FirstChild(); node; node = node->NextSibling(), i++) {
        if (first == thread_count || i % thread_count == first) {
            thread_read(out, node);
        }
    }
    return out;
}

int test_threads()
{
    static const char* const names[] = { "a document per thread", "different elements of a document", "document already read by a thread" };
    const std::string xml = thread_content();
    int failures = 0;
    for (int test = 0; test < 3; test++) {
        bool ok = true;
        for (int i = 0; i < 20; i++) {
            const auto whitespace = i % 2 ? TFSXML_TINYXML2_NAMESPACE::COLLAPSE_WHITESPACE : TFSXML_TINYXML2_NAMESPACE::PRESERVE_WHITESPACE;
            thread_document doc(true, whitespace);
            if (test) {
                doc.Parse(xml.data(), xml.size());
                if (test == 1) {
                    ok &= doc.RootElement()->GetLineNum() == 2; /* The first request of a line number reads all the document */
                }
                else {
                    read_values(static_cast<const thread_node*>(&doc));
                }
            }
            std::string results[thread_count];
            std::vector<std::thread> threads;
            for (size_t t = 0; t < thread_count; t++) {
                threads.push_back(std::thread([&, t] {
                    if (test) {
                        results[t] = thread_read(doc, test == 1 ? t : thread_count);
                    }
                    else {
                        thread_document own(true, whitespace);
                        own.Parse(xml.data(), xml.size());
                        results[t] = thread_read(own, thread_count);
                    }
                }));
            }
            thread_document expected(true, whitespace);
            expected.Parse(xml.data(), xml.size());
            for (size_t t = 0; t < thread_count; t++) {
                threads[t].join();
                ok &= !results[t].empty() && results[t] == thread_read(expected, test == 1 ? t : thread_count);
            }
        }
        if (!ok) {
            printf("FAILED: several threads, %s\n", names[test]);
            failures++;
        }
    }
    printf("Several threads tests: %s\n", failures ? "FAILED" : "OK");
    return failures;
}
#endif

/* Time complexity: contents made of a repeated pattern, the time must increase as the size does (see RegressionTest_Time.c).
 * "#" in the pattern is replaced by a number, different for each one */
const struct time_pattern {
    const char* name;
    const char* begin;
    const char* repeated;
    const char* end;
} time_patterns[] = {
    { "empty elements",             "<r>", "<a/>", "</r>" },
    { "elements with value",        "<r>", "<a>b</a>", "</r>" },
    { "comments",                   "<r>", "<!-- a -->", "</r>" },
    { "comments without end",       "<r>", "<!--", "" },
    { "declarations",               "<r>", "<!A>", "</r>" },
    { "DOCTYPE without end",        "", "<!DOCTYPE a [><a/>", "" },
    { "DOCTYPE declarations",       "<!DOCTYPE a [", "<!ENTITY a 'b>'>", "]><r/>" },
    { "CDATA",                      "<r>", "<![CDATA[a]]>", "</r>" },
    { "CDATA without end",          "<r>", "<![CDATA[", "" },
    { "mixed content",              "<r>", "a<b/>", "</r>" },
    { "text",                       "<r>", "a", "</r>" },
    { "spaces after <",             "<r>", "< a/>", "</r>" },
    { "attributes",                 "<r ", "a#='b' ", "/>" },
    { "attributes and spaces after <", "<r>< a ", "a#='b' ", "/></r>" },
    { "spaces in tag",              "<r", " ", "/>" },
    { "entities in attribute",      "<r a=\"", "&amp;", "\"/>" },
    { "entities in value",          "<r>", "&#x41;", "</r>" },
    { "& in value",                 "<r>", "&", "</r>" },
    { "&# in value",                "<r>", "&#", "</r>" },
    { "&# in value with ; at the end", "<r>", "&#", ";</r>" },
    { "invalid references with ; at the end", "<r>", "&#a", ";</r>" },
    { "long reference",             "<r>&#", "0", ";</r>" },
    { "CR in value",                "<r>", "\r", "a</r>" },
    { "unquoted attributes",        "<r>", "<a b=c>", "</r>" }
};

size_t time_sink;

template<class Node>
void time_visit(const Node* node)
{
    /* Not recursive between siblings */
    for (; node; node = node->NextSibling()) {
        const char* value = node->Value();
        time_sink += value ? strlen(value) + (unsigned)node->GetLineNum() : 0;
        if (node->ToElement()) {
            for (const auto* a = node->ToElement()->FirstAttribute(); a; a = a->Next()) {
                time_sink += strlen(a->Value());
            }
        }
        time_visit(node->FirstChild());
    }
}

/* Line numbers from the last node to the first one */
template<class Node>
void time_visit_back(const Node* node)
{
    for (; node; node = node->PreviousSibling()) {
        time_visit_back(node->LastChild());
        time_sink += (unsigned)node->GetLineNum();
    }
}

double time_measure(const std::string& data)
{
    const clock_t start = clock();
    TFSXML_TINYXML2_NAMESPACE::XMLDocument doc;
    doc.Parse(data.c_str(), data.size());
    time_visit(static_cast<const TFSXML_TINYXML2_NAMESPACE::XMLNode*>(doc.FirstChild()));
    time_visit_back(static_cast<const TFSXML_TINYXML2_NAMESPACE::XMLNode*>(doc.LastChild()));
    return (double)(clock() - start) / CLOCKS_PER_SEC;
}

int test_time()
{
    const double ratio_max = 10, time_floor = 0.005;
    int failures = 0;
    for (size_t p = 0; p < sizeof(time_patterns) / sizeof(time_patterns[0]); p++) {
        double previous = 0;
        for (size_t size = 64 * 1024; size <= 1024 * 1024; size *= 4) {
            std::string data = time_patterns[p].begin;
            for (unsigned i = 0; data.size() < size; i++) {
                for (const char* c = time_patterns[p].repeated; *c; c++) {
                    if (*c == '#' && (c == time_patterns[p].repeated || c[-1] != '&')) {
                        data += std::to_string(i);
                    }
                    else {
                        data += *c;
                    }
                }
            }
            data += time_patterns[p].end;
            double current = time_measure(data);
            const double limit = ratio_max * (std::max)(previous, time_floor);
            for (int i = 1; i < 5 && current > limit; i++) {
                current = (std::min)(current, time_measure(data)); /* The machine may be busy, trying again */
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
    bool update = false, reference = false, dump = false, time = true;
    std::vector<std::string> files;
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "--update") {
            update = true;
        }
        else if (arg == "--reference") {
#ifndef TFSXML_TINYXML2_REFERENCE
            fprintf(stderr, "--reference: tinyxml2 is not available in this build\n");
            return 1;
#endif
            reference = true;
        }
        else if (arg == "--dump") {
            dump = true;
        }
        else if (arg == "--no-time") {
            time = false;
        }
        else if (!arg.empty() && arg[0] == '-') {
            fprintf(stderr, "Usage: %s [--update] [--reference] [--dump] [--no-time] files or directories\n", argv[0]);
            return 1;
        }
        else {
            list_files(arg, files);
        }
    }

    unsigned checked = 0, failed = 0;
    for (size_t i = 0; i < files.size(); i++) {
        const std::string& name = files[i];
        std::string data, expected;
        if (ends_with(name, ".txt") || ends_with(name, ".md")) {
            continue;
        }
        if (!read_file(name, data)) {
            printf("%s: can not be read\n", name.c_str());
            failed++;
            continue;
        }
        checked++;
        const std::string difference = check_decode((const uint8_t*)data.data(), data.size());
        if (!difference.empty()) {
            printf("%s: value not decoded by tfsxml as tinyxml2 does\n%s", name.c_str(), difference.c_str());
            failed++;
            continue;
        }
        const std::string result = dump_all(data, false);
        if (dump) {
            printf("######## %s\n%s", name.c_str(), result.c_str());
        }
        if (update) {
            if (!write_file(name + ".txt", result)) {
                printf("%s.txt: can not be written\n", name.c_str());
                failed++;
            }
            continue;
        }
        if (reference) {
            expected = dump_all(data, true);
        }
        else if (!read_file(name + ".txt", expected)) {
            printf("%s.txt: missing\n", name.c_str());
            failed++;
            continue;
        }
        if (result != expected) {
            printf("%s: different from %s\n", name.c_str(), reference ? "tinyxml2" : (name + ".txt").c_str());
            print_difference(expected, result);
            failed++;
        }
    }
    printf("Files: %u checked, %u failed%s\n", checked, failed, update ? " (updated)" : reference ? " (compared with tinyxml2)" : "");
    if (!update && !dump) {
#ifdef TEST_THREADS
        failed += (unsigned)test_threads();
#endif
        if (time) {
            failed += (unsigned)test_time();
        }
    }
    return failed ? 1 : 0;
}

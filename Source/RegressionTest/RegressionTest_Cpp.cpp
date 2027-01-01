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
 * Unit tests of the C++ layers (C++11 part of tfsxml.h and tfsjson.h)
 */

#include "tfsxml/tfsxml.h"
#include "tfsjson/tfsjson.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static int failures;

#define CHECK(COND) check_result((COND) ? true : false, #COND, __LINE__)

static void check_result(bool ok, const char* text, int line)
{
    if (!ok) {
        printf("FAILED: %s (RegressionTest_Cpp.cpp:%d)\n", text, line);
        failures++;
    }
}

static const char* memory(std::string& s) { return s.data(); }
template<typename Buffer>
static const char* memory(Buffer& b) { return b.reserve(0); }

/* Same for both layers, Buffer is where view() decodes. plain and encoded are "ab" and "a&b" (or "a\"b") once decoded, none has no content */
template<typename View, typename Buffer, typename String>
static void test_view(const String& plain, const String& encoded, const std::string& decoded)
{
    Buffer buffer;
    const String none;

    /* No copy if there is nothing to decode */
    View v = plain.view(buffer);
    CHECK(!plain.is_encoded() && v.data() == plain.buf && v.size() == 2);
    CHECK(v == View("ab") && v != View("a") && v != View("ac") && v[1] == 'b' && std::string(v) == "ab");
    CHECK(plain == "ab" && plain != "a" && plain != "abc" && plain != "ac" && plain != "");
    CHECK(plain == std::string("ab") && plain != std::string("ac") && plain != std::string("ab", 3));
    CHECK(plain == v && plain != View("a") && plain != View());
    CHECK(plain.str() == "ab");

    /* Else in the provided buffer */
    v = encoded.view(buffer);
    CHECK(encoded.is_encoded() && v.data() == memory(buffer) && std::string(v.begin(), v.end()) == decoded);
    CHECK(encoded == decoded.c_str() && encoded == decoded && encoded == v && encoded != "ab" && encoded != std::string("ab") && encoded != View("ab"));
    CHECK(encoded != "" && encoded != "a" && encoded != decoded + 'b' && encoded != 'b' + decoded.substr(1) && encoded != decoded.substr(0, 2) + 'c');
    CHECK(encoded.raw().data() == encoded.buf && encoded.raw().size() == encoded.len && encoded != encoded.raw());
    CHECK(encoded.str() == decoded);

    /* All lengths, in any order */
    for (unsigned i = 0; i < 2000; i++) {
        const std::string end(i * 997 % 2000, 'c');
        const std::string text = std::string(encoded.buf, static_cast<std::size_t>(encoded.len)) + end;
        const std::string expected = decoded + end;
        String longer = encoded;
        longer.buf = text.data();
        longer.len = static_cast<unsigned>(text.size());
        v = longer.view(buffer);
        CHECK(v == View(expected) && v.data() == memory(buffer) && longer.str() == expected && longer == expected && longer != expected + 'c');
    }
    encoded.view(buffer);

    /* No content is not the same as an empty content */
    v = none.view(buffer);
    CHECK(v.empty() && none.raw().empty() && std::string(v).empty() && none.str().empty() && std::string(memory(buffer)) == decoded);
    CHECK(none != "" && none != std::string() && none != View());

    /* Another type */
    struct other_view {
        const char* data;
        std::size_t size;
        other_view(const char* data_, std::size_t size_) : data(data_), size(size_) {}
    };
    CHECK(plain.template view<other_view>(buffer).size == 2 && encoded.template raw<other_view>().data == encoded.buf);
}

static void test_views()
{
    static const std::string xml = "<a x='ab' y='a&amp;b' z=''/>";
    tfsxml::document doc(xml);
    for (auto root : doc) {
        tfsxml::string s[3];
        int i = 0;
        for (auto a : root.attributes()) {
            if (i < 3) {
                s[i++] = a.value;
            }
        }
        CHECK(i == 3 && s[2] && s[2] == "" && s[2] == std::string());
        test_view<tfsxml::string_view, tfsxml::buffer>(s[0], s[1], "a&b");
        test_view<tfsxml::string_view, std::string>(s[0], s[1], "a&b");
    }

    /* To decode, and empty once decoded */
    static const std::string xml_empty = "<a><![CDATA[]]></a>";
    tfsxml::document doc_empty(xml_empty);
    for (auto root : doc_empty) {
        tfsxml::buffer buffer;
        const tfsxml::string s = root.value();
        CHECK(s && s.is_encoded() && s.view(buffer).empty() && s.str().empty() && s == "" && s == std::string() && s == tfsxml::string_view() && s != "a");
    }

    static const std::string json = "[\"ab\",\"a\\\"b\",\"\"]";
    tfsjson::document doc_json(json);
    for (auto root : doc_json) {
        tfsjson::string s[3];
        int i = 0;
        for (auto item : root) {
            if (i < 3) {
                s[i++] = item.value();
            }
        }
        CHECK(i == 3 && s[2] && s[2] == "" && s[2] == std::string());
        test_view<tfsjson::string_view, tfsjson::buffer>(s[0], s[1], "a\"b");
        test_view<tfsjson::string_view, std::string>(s[0], s[1], "a\"b");
    }
}

/* The maximum of float is accepted with the usual counts of digits, its text may be a bit higher than its value */
template<typename Document>
static void test_floats(const std::string& start, const std::string& end)
{
    static const struct {
        const char* text;
        float expected; /* 42: not converted */
    } floats[] = {
        { "1.5", 1.5f }, { "-0.1", -.1f }, { "1e-46", 0 },
        { "3.40282346e+38", FLT_MAX }, { "3.40282347e+38", FLT_MAX }, { "3.4028235e38", FLT_MAX }, { "-3.4028235E38", -FLT_MAX }, { "3.40282356e38", FLT_MAX },
        { "3.40282357e38", 42 }, { "-3.40282357e38", 42 }, { "1e39", 42 }, { "-1e39", 42 }, { "1e309", 42 }
    };
    for (const auto& f : floats) {
        const std::string content = start + f.text + end;
        int count = 0;
        Document doc(content);
        for (auto root : doc) {
            for (auto item : root) {
                const auto v = item.value();
                float value = 42;
                long double long_value = 42;
                double double_value = 42;
                CHECK(v.to(value) == (f.expected != 42) && value == f.expected);
                CHECK(v.to(long_value) == v.to(double_value) && long_value == double_value);
                count++;
            }
        }
        CHECK(count == 1);
    }
}

static void test_xml()
{
    static const std::string xml =
        "<?xml version=\"1.0\"?><!--c-->"
        "<library><magazine><title>No</title></magazine>"
        "<book id=\"1\" lang='&lt;e&gt;'><title>A &amp; B</title><pages>12</pages></book>"
        "<book id=\"2\" price=\"1.5\"><title><![CDATA[C]]></title><pages>-1</pages><new>true</new></book>"
        "<empty/></library>\n";

    /* Everything */
    {
        std::string out;
        tfsxml::document doc(xml);
        CHECK(doc);
        for (auto root : doc) {
            if (root.type() != TFSXML_ELEMENT) {
                out += root.type() == TFSXML_COMMENT ? "comment " : "instruction ";
                continue;
            }
            out += root.name().str() + ' ';
            for (auto item : root) {
                if (item.name() != "book") {
                    out += '(' + item.name().str() + ')';
                    CHECK(item.name() != "empty" || !item.value());
                    continue;
                }
                for (const auto& a : item.attributes()) {
                    out += a.name.str() + '=' + a.value.str() + ' ';
                    CHECK(a.name != "id" || a.value.get<int>() >= 1);
                }
                for (auto field : item) {
                    const tfsxml::string v = field.value();
                    CHECK(v && v == v.str() && !field.value()); /* Read only once */
                    out += field.name().str() + ':' + v.str() + ' ';
                }
            }
        }
        CHECK(out == "instruction comment library (magazine)id=1 lang=<e> title:A & B pages:12 id=2 price=1.5 title:C pages:-1 new:true (empty)");
        CHECK(doc.is_complete());
    }

    /* Loops not done until their end */
    {
        int count = 0;
        tfsxml::document doc(xml.data(), xml.size());
        for (auto root : doc) {
            for (auto item : root) {
                count++;
                for (auto a : item.attributes()) {
                    CHECK(a.name == "id");
                    if (count) {
                        break;
                    }
                }
                for (auto field : item) {
                    CHECK(field.name() == "title");
                    for (auto sub : field) {
                        (void)sub;
                    }
                    CHECK(!item.value() && item.begin() == item.end() && item.attributes().begin() == item.attributes().end()); /* No more the current element */
                    if (count) {
                        break;
                    }
                }
            }
        }
        CHECK(count == 4 && doc.is_complete());
    }
    {
        tfsxml::document doc(xml);
        bool found = false;
        for (auto root : doc) {
            found = root.type() == TFSXML_INSTRUCTION;
            if (found) {
                break;
            }
        }
        CHECK(found && !doc.is_complete());
    }

    /* Count of attributes with all separators, the buffer has the exact size, so a read outside of it is detected by the sanitizers */
    {
        static const struct { const char* xml; int count; } contents[] = {
            { "<a/>", 0 }, { "<a></a>", 0 }, { "<a />", 0 }, { "<a\n></a>", 0 }, { "<a b='1'/>", 1 }, { "<a\nb='1'\tc='2'></a>", 2 }, { "<a\r\n b='1'\r\n c='2'\n/>", 2 }
        };
        for (const auto& content : contents) {
            const std::vector<char> data(content.xml, content.xml + std::strlen(content.xml));
            tfsxml::document doc(data.data(), data.size());
            tfsxml::element last;
            int count = 0;
            for (auto root : doc) {
                for (auto a : root.attributes()) {
                    count += a.value == (count ? "2" : "1");
                }
                last = root;
            }
            CHECK(count == content.count && last.name() == "a" && last.attributes().begin() == last.attributes().end() && doc.is_complete());
        }
    }

    /* Not XML, truncated content */
    {
        const std::string content = "{}", empty;
        tfsxml::document doc(content), doc_empty(empty);
        CHECK(!doc && doc.begin() == doc.end() && !doc.is_complete());
        CHECK(!doc_empty && doc_empty.begin() == doc_empty.end());
    }
    for (std::size_t size = 1; size < xml.size(); size++) {
        std::size_t elements = 0;
        const std::string content = xml.substr(0, size);
        tfsxml::document doc(content);
        for (auto root : doc) {
            for (auto item : root) {
                for (auto field : item) {
                    (void)field;
                    elements++;
                }
            }
        }
        CHECK(elements <= 6 && doc.is_complete() == (size == xml.size() - 1 || size == xml.find("<!--") || size == xml.find("<library")));
    }

    /* Mixed use with the functions of tfsxml.h */
    {
        const std::string content = "<p>a <b>b</b> c</p>";
        tfsxml::document doc(content);
        for (auto p : doc) {
            tfsxml::string t;
            CHECK(p.name() == "p" && !tfsxml_enter(doc.parser()) && !tfsxml_text(doc.parser(), &t) && t == "a ");
            CHECK(!tfsxml_leave(doc.parser()));
        }
        CHECK(doc.is_complete());
    }
}

static void test_json()
{
    static const std::string json =
        "{\"version\":\"1.2\",\"books\":[{\"id\":1,\"t\\u0069tle\":\"A \\u0026 B\",\"tags\":[\"x\",[\"y\"]]},{\"id\":-2,\"new\":true,\"price\":1.5,\"none\":null}],\"last\":300}\n";
    {
        std::string out;
        tfsjson::document doc(json);
        CHECK(doc);
        for (auto root : doc) {
            CHECK(root.type() == TFSJSON_OBJECT && !root.name() && !root.value());
            for (auto member : root) {
                if (member.name() == "last") {
                    signed char c = 42;
                    unsigned char u = 42;
                    const tfsjson::string v = member.value();
                    CHECK(!v.to(c) && c == 42 && !v.to(u) && u == 42 && v.get<short>() == 300 && v.get<unsigned long long>() == 300 && v.get<float>() == 300.f && v.get(true));
                }
                if (member.name() != "books") {
                    out += member.name().str() + ' ';
                    continue;
                }
                for (auto book : member) {
                    CHECK(!book.name());
                    for (auto field : book) {
                        if (field.name() == "tags") {
                            for (auto tag : field) {
                                out += '[' + tag.value().str() + ']';
                                if (!out.empty()) {
                                    break;
                                }
                            }
                        }
                        else if (field.type() == TFSJSON_BOOLEAN) {
                            out += field.value().get<bool>() ? "yes " : "no ";
                        }
                        else {
                            out += field.name().str() + '=' + field.value().str() + ' ';
                        }
                    }
                }
            }
        }
        CHECK(out == "version id=1 title=A & B [x]id=-2 yes price=1.5 none=null last ");
        CHECK(doc.is_complete());
    }

    /* Algorithms */
    {
        const std::string content = "[1,2,3]";
        tfsjson::document doc(content);
        for (auto root : doc) {
            CHECK(std::count_if(root.begin(), root.end(), [](const tfsjson::element& e) { return e.value().get<int>() > 1; }) == 2);
        }
        CHECK(doc.is_complete());
    }

    /* Root number, several root values */
    {
        const std::string content = "1 2 3";
        int sum = 0;
        tfsjson::document doc(content);
        for (auto root : doc) {
            sum += root.value().get<int>();
        }
        CHECK(sum == 6 && doc.is_complete());
    }

    /* Malformed content: what follows the refused element is read */
    {
        const std::string content = "{\"a\":[1,,2],\"b\":3}";
        int sum = 0;
        tfsjson::document doc(content);
        for (auto root : doc) {
            for (auto member : root) {
                for (auto item : member) {
                    sum += item.value().get<int>();
                }
                sum += 10 * member.value().get<int>();
            }
        }
        CHECK(sum == 31 && !doc.is_complete());
    }
    for (const char* content : { "[nul]", "[1", "1}", "[1] a", "tru", "[1 2]" }) {
        const std::string s = content;
        tfsjson::document doc(s);
        CHECK(doc);
        for (auto root : doc) {
            root.value();
            for (auto item : root) {
                item.value();
            }
        }
        CHECK(!doc.is_complete());
    }
    {
        const std::string content = "<a/>";
        tfsjson::document doc(content);
        CHECK(!doc && doc.begin() == doc.end() && !doc.is_complete());
    }
}

/* Contents of more than 4 GiB, if it is possible (64-bit program and enough memory). This memory is usually not really used, because it is only read */
static void test_big()
{
    std::size_t size = (static_cast<std::size_t>(1) << 16 << 16) + 1000; /* 1000 in a 32-bit program */
    char* const buf = size > 1000 ? static_cast<char*>(calloc(size, 1)) : nullptr;
    std::size_t len = 0;
    if (!buf) {
        return;
    }
    memcpy(buf, "<a>", 3);
    memcpy(buf + size - 4, "</a>", 4);
    {
        tfsxml::document doc(buf, size);
        for (auto e : doc) {
            len = e.value().raw().size();
        }
        CHECK(len == size - 7 && doc.is_complete());
    }
    memcpy(buf, " [\"", 3);
    memcpy(buf + size - 4, "  \"]", 4);
    {
        tfsjson::document doc(buf, size);
        for (auto list : doc) {
            for (auto e : list) {
                len = e.value().raw().size();
            }
        }
        CHECK(len == size - 5 && doc.is_complete());
    }
    free(buf);
}

int main()
{
    test_views();
    test_floats<tfsxml::document>("<a><b>", "</b></a>");
    test_floats<tfsjson::document>("[", "]");
    test_xml();
    test_json();
    test_big();
    printf("C++ layers unit tests: %s\n", failures ? "FAILED" : "OK");
    return failures ? 1 : 0;
}

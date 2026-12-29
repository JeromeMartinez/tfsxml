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
 * Unit tests of the C++ layers (tfsxml.hpp and tfsjson.hpp)
 */

#include "tfsxml/tfsxml.hpp"
#include "tfsjson/tfsjson.hpp"
#include <algorithm>
#include <cstdio>
#include <string>

static int failures;

#define CHECK(COND) check_result((COND) ? true : false, #COND, __LINE__)

static void check_result(bool ok, const char* text, int line)
{
    if (!ok) {
        printf("FAILED: %s (RegressionTest_Cpp.cpp:%d)\n", text, line);
        failures++;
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
                    break;
                }
                for (auto field : item) {
                    CHECK(field.name() == "title");
                    for (auto sub : field) {
                        (void)sub;
                    }
                    CHECK(!item.value() && item.begin() == item.end() && item.attributes().begin() == item.attributes().end()); /* No more the current element */
                    break;
                }
            }
        }
        CHECK(count == 4 && doc.is_complete());
    }
    {
        tfsxml::document doc(xml);
        for (auto root : doc) {
            CHECK(root.type() == TFSXML_INSTRUCTION);
            break;
        }
        CHECK(!doc.is_complete());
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
                                break;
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

int main()
{
    test_xml();
    test_json();
    printf("C++ layers unit tests: %s\n", failures ? "FAILED" : "OK");
    return failures ? 1 : 0;
}

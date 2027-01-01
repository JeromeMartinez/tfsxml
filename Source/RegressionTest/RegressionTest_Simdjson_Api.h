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
 * Unit tests of the On-Demand API of simdjson
 *
 * Included once per implementation, see RegressionTest_Simdjson_Dump.h: the
 * expected results are the ones of simdjson
 */

#include <cstdlib>
#include <map>
#include <sstream>

namespace TEST_NAMESPACE
{

/* Same namespace as in a program using simdjson */
namespace simdjson = TEST_SIMDJSON;

class api_test
{
public:
    int failures;
    api_test() : failures(0) {}

    int run()
    {
        example();
        objects();
        arrays();
        numbers();
        strings();
        allocators();
        documents();
        errors();
        pointers();
        streams();
        events();
        tools();
#if SIMDJSON_EXCEPTIONS
        conversions();
#endif
#if SIMDJSON_SUPPORTS_CONCEPTS
        types();
#endif
#ifndef TEST_IS_REFERENCE
        differences();
#endif
        return failures;
    }

private:
#define CHECK(COND) check((COND) ? true : false, #COND, __LINE__)
    void check(bool ok, const char* text, int line)
    {
        if (!ok) {
            printf("FAILED: %s (RegressionTest_Simdjson_Api.h:%d)\n", text, line);
            failures++;
        }
    }
    /* Expected value or error. The value is moved out of the result, as with "get()" */
    template<typename T, typename U> static bool is(simdjson_result<T> x, const U& expected)
    {
        T value;
        return !std::move(x).get(value) && value == T(expected);
    }
    template<typename T> static bool is(simdjson_result<T> x, error_code expected) { return x.error() == expected; }
    static bool is(simdjson_result<std::string_view> x, const char* expected)
    {
        std::string_view value;
        return !std::move(x).get(value) && std::string(value.data(), value.size()) == expected;
    }

    /* A register may have more precision than double (32-bit programs without SSE2) */
    static double rounded(double x)
    {
        volatile double result = x;
        return result;
    }

    /* Content with its parser, other functions are the ones of the document */
    struct content : public ondemand::document {
        ondemand::parser        parser;
        simdjson::padded_string json;
        error_code              error;
        content(const std::string& s) : json(s) { error = parser.iterate(json).get(static_cast<ondemand::document&>(*this)); }
    };
    /* First element of an array */
    struct element : public content {
        ondemand::value value;
        element(const std::string& s) : content(s) { error = error ? error : this->at(0).get(value); }
    };

    void example()
    {
        const simdjson::padded_string json(std::string("[\n  { \"make\": \"Toyota\", \"model\": \"Camry\", \"year\": 2018, \"tire_pressure\": [ 40.1, 39.9 ] },\n"
                                                       "  { \"make\": \"Kia\", \"model\": \"Soul\", \"year\": 2012, \"tire_pressure\": [ 30.5, 31.0, 28.5 ] }\n]\n"));
        ondemand::parser parser;
        ondemand::document doc;
        std::string out;
        CHECK(!parser.iterate(json).get(doc));
        for (auto car : doc.get_array()) {
            std::string_view make;
            uint64_t year = 0;
            double sum = 0;
            CHECK(!car["make"].get(make));
            CHECK(!car["year"].get(year));
            for (auto pressure : car["tire_pressure"]) {
                double x = 0;
                CHECK(!pressure.get(x));
                sum += x;
            }
            out += std::string(make.data(), make.size()) + ' ' + std::to_string(year) + ' ' + std::to_string((int)sum) + ' ';
        }
        CHECK(out == "Toyota 2018 80 Kia 2012 90 ");
        CHECK(doc.at_end());
    }

    void objects()
    {
        content doc("{ \"a\" : 1, \"\\u0062\": {\"x\":[{\"y\":2}],\"z\":3}, \"c\":\"d\", \"a\":4, \"e\":{} } ");
        ondemand::object object;
        ondemand::value value;
        CHECK(!doc.error && !doc.get_object().get(object));
        CHECK(is(object.count_fields(), 5U));
        CHECK(is(object.is_empty(), false));
        CHECK(!object.find_field_unordered("e").get(value) && is(value.count_fields(), 0U));

        /* All the fields, some are not read. simdjson provides the decoded name once */
        std::string out;
        CHECK(is(object.reset(), true));
        for (auto item : object) {
            ondemand::field field;
            std::string_view key;
            CHECK(!std::move(item).get(field));
            CHECK(!field.unescaped_key().get(key));
            out += std::string(key.data(), key.size()) + ' ';
            if (key == std::string_view("b")) {
                CHECK(is(field.value()["x"].at(0)["y"].get_uint64(), 2U));
            }
            if (key == std::string_view("c")) {
                CHECK(is(field.value().get_string(), "d"));
            }
        }
        CHECK(out == "a b c a e ");
        CHECK(doc.at_end());
        out.clear();
        CHECK(is(object.reset(), true));
        for (auto item : object) {
            ondemand::field field;
            std::string name;
            CHECK(!std::move(item).get(field));
            const std::string_view key = field.escaped_key(), token = field.key_raw_json_token();
            CHECK(field.key() == key);
            out += std::string(key.data(), key.size()) + std::string(token.data(), token.size());
            CHECK(!field.unescaped_key(name));
            out += name + ' ';
        }
        CHECK(out == "a\"a\" a \\u0062\"\\u0062\"b c\"c\"c a\"a\"a e\"e\"e ");

        /* Search in any order, or in the same order as in the content */
        doc.rewind();
        CHECK(is(doc["c"].get_string(), "d"));
        CHECK(is(doc["a"].get_uint64(), 4U));
        CHECK(is(doc["a"].get_uint64(), 1U));
        CHECK(is(doc["b"], simdjson::NO_SUCH_FIELD));
        CHECK(is(doc["\\u0062"]["z"].get_uint64(), 3U));
        doc.rewind();
        CHECK(is(doc.find_field("a").get_uint64(), 1U));
        CHECK(is(doc.find_field("a").get_uint64(), 4U));
        CHECK(is(doc.find_field("c"), simdjson::NO_SUCH_FIELD));

        /* Text of the values */
        doc.rewind();
        CHECK(!doc["\\u0062"].get(value));
        CHECK(is(value.raw_json(), "{\"x\":[{\"y\":2}],\"z\":3}"));
        CHECK(is(doc["a"].raw_json_token(), "4"));
        CHECK(is(doc["e"].get_object().raw_json(), "{}"));
        CHECK(is(simdjson::to_json_string(doc), "{ \"a\" : 1, \"\\u0062\": {\"x\":[{\"y\":2}],\"z\":3}, \"c\":\"d\", \"a\":4, \"e\":{} }"));
    }

    void arrays()
    {
        content doc("[1,[],[2,[3]],\"a\",{\"b\":5}]");
        ondemand::array array;
        CHECK(!doc.error && !doc.get_array().get(array));
        CHECK(is(array.count_elements(), 5U));
        CHECK(is(array.is_empty(), false));
        CHECK(is(array.at(3).get_string(), "a"));
        CHECK(is(array.reset(), true));
        CHECK(is(array.at(5), simdjson::INDEX_OUT_OF_BOUNDS));
        CHECK(is(array.reset(), true));
        size_t count = 0;
        for (auto item : array) {
            ondemand::value value;
            ondemand::json_type type = ondemand::json_type::null;
            CHECK(!item.get(value));
            CHECK(!value.type().get(type));
            switch (count++) {
            case 0: CHECK(type == ondemand::json_type::number && is(value.is_scalar(), true) && is(value.is_string(), false)); break;
            case 1: CHECK(type == ondemand::json_type::array && is(value.count_elements(), 0U) && is(value.is_scalar(), false)); break;
            case 2: CHECK(type == ondemand::json_type::array && is(value.at(1).at(0).get_int64(), 3)); break;
            case 3: CHECK(type == ondemand::json_type::string && is(value.is_string(), true)); break;
            default: CHECK(type == ondemand::json_type::object && is(value["b"].get_double(), 5.0) && value.current_depth() == 2);
            }
        }
        CHECK(count == 5);
        /* Loop not done until its end, then another one */
        CHECK(is(array.reset(), true));
        for (auto item : array) {
            CHECK(is(item.get_uint64(), 1U));
            if (count++ == 5) {
                break;
            }
        }
        CHECK(count == 6);
        CHECK(is(array.reset(), true));
        count = 0;
        for (auto item : array) {
            count += !item.error();
        }
        CHECK(count == 5);
        CHECK(is(array.raw_json(), "[1,[],[2,[3]],\"a\",{\"b\":5}]"));
    }

    void numbers()
    {
        content doc("[0,-1,1.5,18446744073709551615,-9223372036854775808,1E3,\"12\",\"-0.5\",300,1e400,18446744073709551616,0.1,-0,1.0]");
        std::vector<ondemand::value> v;
        CHECK(!doc.error);
        for (auto item : doc.get_array()) {
            ondemand::value value;
            CHECK(!item.get(value));
            v.push_back(value);
            switch (v.size() - 1) {
            case 0:
                CHECK(is(value.is_integer(), true) && !value.is_negative() && is(value.get_number_type(), ondemand::number_type::signed_integer));
                CHECK(is(value.get_uint64(), 0U));
                break;
            case 1:
                CHECK(value.is_negative() && is(value.get_uint64(), simdjson::INCORRECT_TYPE) && is(value.get_uint8(), simdjson::INCORRECT_TYPE));
                CHECK(is(value.get_int8(), -1));
                break;
            case 2:
                CHECK(is(value.is_integer(), false) && is(value.get_number_type(), ondemand::number_type::floating_point_number));
                CHECK(is(value.get_int64(), simdjson::INCORRECT_TYPE) && is(value.get_string(), simdjson::INCORRECT_TYPE));
                CHECK(is(value.get_float(), 1.5F));
                break;
            case 3: {
                ondemand::number number;
                CHECK(is(value.get_number_type(), ondemand::number_type::unsigned_integer) && is(value.get_int64(), simdjson::INCORRECT_TYPE));
                CHECK(!value.get_number().get(number) && number.is_uint64() && number.get_uint64() == UINT64_MAX && rounded(number.as_double()) == 18446744073709551616.0);
                break;
            }
            case 4: CHECK(is(value.get_int64(), INT64_MIN)); break;
            case 5: CHECK(is(value.get_uint64(), simdjson::INCORRECT_TYPE) && is(value.get_double(), 1000.0)); break;
            case 6: CHECK(is(value.get_uint64(), simdjson::INCORRECT_TYPE) && is(value.get_double_in_string(), 12.0)); break;
            case 7: CHECK(is(value.get_uint64_in_string(), simdjson::INCORRECT_TYPE) && is(value.get_float_in_string(), -0.5F)); break;
            case 8: CHECK(is(value.get_uint16(), 300)); break;
            case 9: CHECK(is(value.get_double(), simdjson::NUMBER_ERROR)); break;
            case 10: CHECK(is(value.get_number_type(), ondemand::number_type::big_integer) && is(value.get_number(), simdjson::BIGINT_ERROR) && is(value.get_double(), 18446744073709551616.0)); break;
            case 11: CHECK(is(value.get_double(), 0.1)); break;
            case 12: CHECK(is(value.get_int64(), 0)); break;
            default: CHECK(is(value.get_int64(), simdjson::INCORRECT_TYPE) && is(value.get_double(), 1.0));
            }
        }
        CHECK(v.size() == 14 && doc.at_end());
        CHECK(is(element("[300]").value.get_uint8(), simdjson::NUMBER_OUT_OF_RANGE));
        CHECK(is(element("[128]").value.get_int8(), simdjson::NUMBER_OUT_OF_RANGE));
        CHECK(is(element("[-123456789012345678]").value.get_int64(), -123456789012345678LL));
        CHECK(is(element("[\"-12\"]").value.get_int64_in_string(), -12));

        /* Integer which is in the range of double or not */
        for (size_t count = 307; count < 312; count++) {
            const std::string integer = "1" + std::string(count, '0');
            const simdjson::error_code expected = count > 308 ? simdjson::NUMBER_ERROR : simdjson::SUCCESS;
            CHECK(content("[" + integer + "]").validate() == expected && content(integer + " ").validate() == expected && content("{\"a\":-" + integer + "}").validate() == expected);
            CHECK(element("[" + integer + "]").value.get_double().error() == expected && is(element("[" + integer + "]").value.get_number(), simdjson::BIGINT_ERROR));
        }

        /* Long numbers */
        CHECK(is(content("1." + std::string(1080, '0')).get_double(), 1.0));
        CHECK(is(element("[1." + std::string(2000, '0') + "]").value.get_double(), 1.0));

#ifndef TFSJSON_NO_LIBC /* Else the last digits may be different */
        /* Nearest float, and not the nearest double which is then rounded: middle of 2 float numbers, and of the biggest one and what would be the next one */
        CHECK(is(element("[1.000000059604644775390625]").value.get_float(), 1.0F));
        CHECK(is(element("[1.00000005960464477539062500000000000000000001]").value.get_float(), 1.00000011920928955F));
        CHECK(is(element("[340282356779733661637539395458142568447.9]").value.get_float(), 340282346638528859811704183484516925440.0F));
        CHECK(is(element("[-340282356779733661637539395458142568447]").value.get_float(), -340282346638528859811704183484516925440.0F));
        CHECK(is(element("[340282356779733661637539395458142568448]").value.get_float(), simdjson::NUMBER_ERROR));
        CHECK(is(element("[340282356779733661637539395458142568448]").value.get_double(), 340282356779733661637539395458142568448.0));
#endif
    }

    void strings()
    {
        content doc("[\"\",\"a\\\"\\\\\\/\\b\\f\\n\\r\\t\\u0041\\u00e9\\u20AC\\uD83D\\uDE00\",\"\\uD800\",\"\xC3\xA9\",\"" + std::string(100, 'b') + "\\n" + std::string(100, 'c') + "\"]");
        size_t count = 0;
        CHECK(!doc.error);
        for (auto item : doc.get_array()) {
            std::string s = "previous";
            ondemand::value value;
            CHECK(!item.get(value));
            switch (count++) {
            case 0: CHECK(is(value.get_string(), "")); break;
            case 1: {
                ondemand::raw_json_string raw;
                CHECK(is(value.raw_json_token(), "\"a\\\"\\\\\\/\\b\\f\\n\\r\\t\\u0041\\u00e9\\u20AC\\uD83D\\uDE00\""));
                CHECK(!value.get_raw_json_string().get(raw) && raw.raw()[1] == '\\' && !raw.is_equal("a") && raw != std::string_view("a"));
                break;
            }
            case 2:
                CHECK(is(value.get_string(), simdjson::STRING_ERROR));
                CHECK(is(value.get_string(true), "\xEF\xBF\xBD"));
                break;
            case 3: CHECK(!value.get_string(s) && s == "\xC3\xA9"); break;
            default: CHECK(!value.get_string(s) && s == std::string(100, 'b') + '\n' + std::string(100, 'c'));
            }
        }
        CHECK(count == 5);
        CHECK(is(element("[\"a\\\"\\\\\\/\\b\\f\\n\\r\\t\\u0041\\u00e9\\u20AC\\uD83D\\uDE00\"]").value.get_string(), "a\"\\/\b\f\n\r\tA\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80"));
        CHECK(is(element("[\"\\uD800\"]").value.get_wobbly_string(), "\xED\xA0\x80"));
        CHECK(is(element("[\"\\q\"]").value.get_string(), simdjson::STRING_ERROR));
        CHECK(is(element("[\"\\u12\"]").value.get_string(), simdjson::STRING_ERROR));

        /* All strings of a document can be used together */
        content names("{\"a\":\"b\\n\",\"c\":\"d\\n\"}");
        std::string_view a, c;
        CHECK(!names["a"].get(a) && !names["c"].get(c) && a == std::string_view("b\n") && c == std::string_view("d\n"));
    }

    /* Memory of a parser from functions of the program */
    struct memory {
        size_t size;    /* Allocated and not yet released */
        int    count;   /* Calls of allocate() */
        int    limit;
        static void* allocate(void* context, size_t size) noexcept
        {
            memory* const m = static_cast<memory*>(context);
            if (m->count >= m->limit) {
                return nullptr;
            }
            m->count++;
            m->size += size;
            return std::malloc(size);
        }
        static void deallocate(void* context, void* pointer, size_t size) noexcept
        {
            static_cast<memory*>(context)->size -= size;
            std::free(pointer);
        }
    };
    void allocators()
    {
        memory first = { 0, 0, 1000 }, second = { 0, 0, 1000 }, none = { 0, 0, 0 };
        const simdjson::buffer_allocator allocator_1 = { memory::allocate, memory::deallocate, &first };
        const simdjson::buffer_allocator allocator_2 = { memory::allocate, memory::deallocate, &second };
        const simdjson::buffer_allocator allocator_3 = { memory::allocate, memory::deallocate, &none };
        {
            ondemand::parser parser;
            CHECK(!parser.get_allocator());
            parser.set_allocator(&allocator_1);
            CHECK(parser.get_allocator() == &allocator_1);
            for (size_t size = 10; size < 100000; size *= 3) {
                /* Each content needs more memory, the second allocator is then used for the new memory */
                const simdjson::padded_string json('"' + std::string(size, 'a') + "\\n\"");
                ondemand::document doc;
                CHECK(!parser.iterate(json).get(doc) && is(doc.get_string(), (std::string(size, 'a') + '\n').c_str()));
                if (size > 1000) {
                    parser.set_allocator(&allocator_2);
                }
            }
            CHECK(first.count && !first.size && second.count && second.size);
            ondemand::parser moved(std::move(parser));
            CHECK(moved.get_allocator() == &allocator_2);
        }
        CHECK(!second.size);

        const simdjson::padded_string json(std::string("[\"a\"]"));
        ondemand::parser parser;
        ondemand::document doc;
        std::string_view s;
        parser.set_allocator(&allocator_3);
        error_code error = parser.iterate(json).get(doc);
        CHECK((error ? error : doc.at(0).get_string().get(s)) == simdjson::MEMALLOC);
        parser.set_allocator(nullptr);
        CHECK(!parser.iterate(json).get(doc) && is(doc.at(0).get_string(), "a"));
    }

    void documents()
    {
        /* A single value */
        CHECK(is(content(" 12 ").get_uint64(), 12U));
        CHECK(is(content("-1.5").get_double(), -1.5));
        CHECK(is(content("\"a\"").get_string(), "a"));
        CHECK(is(content("true").get_bool(), true));
        CHECK(is(content("null").is_null(), true));
        CHECK(is(content("1").get_value(), simdjson::SCALAR_DOCUMENT_AS_VALUE));
        CHECK(is(content("1 2").get_uint64(), simdjson::TRAILING_CONTENT));
        CHECK(is(content("[1]").type(), ondemand::json_type::array));
        content empty(" { } ");
        CHECK(is(empty.count_fields(), 0U));

        /* Start of the document again */
        content doc("{\"a\":[1,2],\"b\":3}");
        ondemand::value value;
        CHECK(is(doc["b"].get_uint64(), 3U));
        doc.rewind();
        CHECK(!doc.at_end() && doc.is_alive());
        CHECK(is(doc.find_field("a").at(1).get_uint64(), 2U));
        doc.rewind();
        CHECK(!doc.get_value().get(value) && is(value.type(), ondemand::json_type::object));
        CHECK(!doc.validate());

        /* Memory of the parser used for several contents. Nothing is modified in the content */
        const std::string json = "{\"a\":\"b\\n\"}";
        ondemand::parser parser;
        for (int i = 0; i < 3; i++) {
            ondemand::document other;
            const simdjson::padded_string padded(json);
            CHECK(!parser.iterate(padded).get(other) && is(other["a"].get_string(), "b\n"));
            CHECK(std::string(padded.data(), padded.size()) == json);
        }
        CHECK(is(parser.iterate("", 0, 64), simdjson::EMPTY));
    }

    /* First error found when everything is read */
    static error_code first_error(const std::string& s)
    {
        content doc(s);
        return doc.error ? doc.error : doc.validate();
    }
    void errors()
    {
        CHECK(!first_error("[1,2.5,\"a\",{\"b\":null},[],{},true,false]"));
        CHECK(first_error("  ") == simdjson::EMPTY);
        CHECK(first_error("{\"a\":1") == simdjson::INCOMPLETE_ARRAY_OR_OBJECT);
        CHECK(first_error("[1 2]") == simdjson::TAPE_ERROR);
        CHECK(first_error("[1,]") == simdjson::TAPE_ERROR);
        CHECK(first_error("[,1]") == simdjson::TAPE_ERROR);
        CHECK(first_error("{\"a\" 1}") == simdjson::TAPE_ERROR);
        CHECK(first_error("{a:1}") == simdjson::TAPE_ERROR);
        CHECK(first_error("{1:2}") == simdjson::TAPE_ERROR);
        CHECK(first_error("[tru]") == simdjson::T_ATOM_ERROR);
        CHECK(first_error("[fals]") == simdjson::F_ATOM_ERROR);
        CHECK(first_error("[nul]") == simdjson::N_ATOM_ERROR);
        CHECK(first_error("[01]") == simdjson::NUMBER_ERROR);
        CHECK(first_error("[1.]") == simdjson::NUMBER_ERROR);
        CHECK(first_error("[-]") == simdjson::NUMBER_ERROR);
        CHECK(first_error("[\"\x01\"]") == simdjson::UNESCAPED_CHARS);
        CHECK(first_error("[\"\xFF\"]") == simdjson::UTF8_ERROR);
        CHECK(first_error("[\"\\x\"]") == simdjson::STRING_ERROR);
        CHECK(first_error("1 2") == simdjson::TRAILING_CONTENT);
        CHECK(simdjson::error_message(simdjson::NO_SUCH_FIELD) != std::string() && simdjson::error_message(simdjson::NO_SUCH_FIELD) != std::string(simdjson::error_message(simdjson::SUCCESS)));

        /* An error in a value does not prevent from reading the next ones */
        content doc("[nope,1x,{\"a\":01,\"b\":2},3]");
        size_t count = 0;
        for (auto item : doc.get_array()) {
            switch (count++) {
            case 0: CHECK(is(item.get_bool(), simdjson::INCORRECT_TYPE)); break;
            case 1: CHECK(is(item.get_uint64(), simdjson::NUMBER_ERROR)); break;
            case 2: CHECK(is(item["b"].get_uint64(), 2U)); break;
            default: CHECK(is(item.get_uint64(), 3U));
            }
        }
        CHECK(count == 4);
    }

    struct counter {
        size_t* count;
        void operator()(ondemand::value value) const { *count += !value.type().error(); }
    };
    void pointers()
    {
        content doc("{\"a/b\":{\"~\":[1,2,{\"c\":3}]},\"d\":[{\"e\":4},{\"e\":5}]}");
        size_t count = 0;
        CHECK(is(doc.at_pointer("/a~1b/~0/2/c").get_uint64(), 3U));
        CHECK(is(doc.at_pointer("/d/1/e").get_uint64(), 5U));
        CHECK(is(doc.at_pointer("/d/2"), simdjson::INDEX_OUT_OF_BOUNDS));
        CHECK(is(doc.at_pointer("/f"), simdjson::NO_SUCH_FIELD));
        CHECK(is(doc.at_pointer("d"), simdjson::INVALID_JSON_POINTER));
        CHECK(is(doc.at_path("$.d[0].e").get_uint64(), 4U));
        CHECK(is(doc.at_path("$.d["), simdjson::INVALID_JSON_POINTER));
        counter c = { &count };
        doc.rewind();
        CHECK(!doc.for_each_at_path_with_wildcard("$.d[*].e", c) && count == 2);
    }

    /* Text of each document, then size of what is not provided at the end */
    static std::string stream(const std::string& s, size_t batch_size, simdjson::stream_format format)
    {
        ondemand::parser parser;
        ondemand::document_stream documents;
        const simdjson::padded_string json(s);
        std::string out;
        if (parser.iterate_many(json, batch_size, format).get(documents)) {
            return "error";
        }
        for (auto i = documents.begin(); i != documents.end(); ++i) {
            auto doc = *i;
            if (doc.error()) {
                out += "error";
                break;
            }
            ondemand::json_type type = ondemand::json_type::null;
            out += doc.type().get(type) ? '?' : type == ondemand::json_type::object ? 'o' : 'v';
            out += std::to_string(i.current_index()) + '(' + std::string(i.source().data(), i.source().size()) + ')';
        }
        return out + std::to_string(documents.truncated_bytes());
    }
    void streams()
    {
        CHECK(stream("", 100, simdjson::stream_format::whitespace_delimited) == "0");
        CHECK(stream("{\"a\":1} {\"b\":[2]}\n3 \"c\" ", 100, simdjson::stream_format::whitespace_delimited) == "o0({\"a\":1})o8({\"b\":[2]})v18(3)v20(\"c\")0");
        CHECK(stream("{\"a\":1}[2]{\"b\":3}", 100, simdjson::stream_format::whitespace_delimited) == "o0({\"a\":1})v7([2])o10({\"b\":3})0");
        CHECK(stream("[1],{\"a\":2} , [3]", 100, simdjson::stream_format::comma_delimited) == "v0([1])o4({\"a\":2})v14([3])0");
        CHECK(stream("[1] [2] [3", 100, simdjson::stream_format::whitespace_delimited) == "v0([1])v4([2])2");
        const std::string many(1000, ' ');
        CHECK(stream("[1]" + many + "[2]", 64, simdjson::stream_format::whitespace_delimited) == "v0([1])v1003([2])0");
    }

    void events()
    {
        content doc("{\"a\":[1,-2,0.5,18446744073709551615],\"\\u0062\":{\"c\":\"\\n\"},\"d\":[true,false,null],\"e\":{}}");
        visitor v(doc.json.data());
        CHECK(!doc.visit(v));
        CHECK(v.out == "{ key=\"a\"[ =1 @=6 =-2 @=8 =0.5 @=11 =18446744073709551615 @=15]4 key=\"b\"{ key=\"c\" string=\"\\x0A\"}1 key=\"d\"[ bool=1 bool=0 null]3 key=\"e\"{}0}4");
    }

    void tools()
    {
        /* Strings followed by readable bytes */
        const simdjson::padded_string empty, text(std::string("abc")), copy(text.data(), text.size());
        CHECK(!empty.size() && text.size() == 3 && std::string(copy.data()) == "abc" && text.data()[3] == '\0');
        const simdjson::padded_string_view view(text);
        CHECK(view.size() == 3 && view.padding() >= simdjson::SIMDJSON_PADDING);
        CHECK(simdjson::padded_string::load("absent file").error() == simdjson::IO_ERROR);
        ondemand::parser parser;
        ondemand::document doc;
        std::string s = "[1]";
        CHECK(!parser.iterate(s).get(doc) && is(doc.at(0).get_uint64(), 1U));

        /* Whitespaces removed */
        const std::string json = " { \"a b\" : [ 1 , \"\\\" \" ] ,\n\"c\":\ttrue } ";
        std::string out(json.size() + 64, 'x');
        size_t size = 0;
        CHECK(!simdjson::minify(json.data(), json.size(), &out[0], size) && out.substr(0, size) == "{\"a b\":[1,\"\\\" \"],\"c\":true}");

        CHECK(simdjson::validate_utf8("a\xC3\xA9\xF0\x9F\x98\x80", 7) && !simdjson::validate_utf8("a\xC3", 2) && !simdjson::validate_utf8("\xED\xA0\x80", 3) && !simdjson::validate_utf8("\xC0\x80", 2));
        CHECK(simdjson::get_active_implementation()->validate_utf8("a", 1) && !simdjson::get_active_implementation()->name().empty());
        CHECK(simdjson::get_available_implementations().size() && !simdjson::get_available_implementations()["absent"]);

        std::ostringstream stream;
        stream << simdjson::NO_SUCH_FIELD << ' ' << ondemand::json_type::array;
        CHECK(stream.str() == simdjson::error_message(simdjson::NO_SUCH_FIELD) + std::string(" array"));
    }

#ifndef TEST_IS_REFERENCE
    /* What is not the same with simdjson, see Source/Doc/Simdjson.md */
    void differences()
    {
        /* Nothing is needed after the content */
        const std::string json = "{\"a\":\"\\q\",\"b\":\"\xFF\",\"c\":[1,[2,3],4],\"d\":{\"e\":5},\"f\":\"g\"}";
        ondemand::parser parser;
        ondemand::document doc;
        ondemand::value c, d, first, second;
        CHECK(!parser.iterate(json.data(), json.size(), json.size()).get(doc));

        /* Values read in any order and several times, only what is requested is checked */
        CHECK(!doc["c"].get(c) && !doc["d"].get(d) && !c.at(0).get(first) && !c.at(1).get(second));
        CHECK(is(doc["f"].get_string(), "g"));
        CHECK(is(second.at(1).get_uint64(), 3U) && is(d["e"].get_uint64(), 5U) && is(first.get_uint64(), 1U) && is(second.at(0).get_uint64(), 2U));
        CHECK(is(c.count_elements(), 3U) && is(c.at(2).get_uint64(), 4U) && is(c.at(0).get_uint64(), 1U));
        CHECK(is(doc["a"].get_string(), simdjson::STRING_ERROR) && is(doc["b"].get_string(), simdjson::UTF8_ERROR));
        CHECK(is(doc["f"].get_string(), "g"));

        /* No limit of length if the document is only a number */
        const std::string number = "1." + std::string(2000, '0');
        CHECK(!content(number).validate() && is(content(number).get_double(), 1.0));
        CHECK(is(content('"' + number + '"').get_float_in_string(), 1.0F) && is(content('"' + number + '"').get_double(), simdjson::INCORRECT_TYPE));
    }
#endif

#if SIMDJSON_EXCEPTIONS
    void conversions()
    {
        content doc("{\"a\":1,\"b\":-2,\"c\":1.5,\"d\":\"e\",\"f\":true,\"g\":[1,2],\"h\":{\"i\":3}}");
        uint64_t a = doc["a"];
        int64_t b = doc["b"];
        double c = doc["c"];
        std::string_view d = doc["d"];
        bool f = doc["f"];
        uint64_t sum = 0;
        CHECK(a == 1 && b == -2 && c == 1.5 && d == std::string_view("e") && f);
        for (uint64_t x : doc["g"]) {
            sum += x;
        }
        for (auto field : ondemand::object(doc["h"])) {
            sum += uint64_t(field.value());
        }
        CHECK(sum == 6);
        CHECK(doc["a"].get<double>().value() == 1.0);
        bool is_thrown = false;
        try {
            b = doc["absent"];
        }
        catch (const simdjson::simdjson_error& e) {
            is_thrown = e.error() == simdjson::NO_SUCH_FIELD && std::string(e.what()) == simdjson::error_message(simdjson::NO_SUCH_FIELD);
        }
        CHECK(is_thrown);
        std::ostringstream stream;
        stream << doc["g"] << doc["h"];
        CHECK(stream.str() == "[1,2]{\"i\":3}");
    }
#endif

#if SIMDJSON_SUPPORTS_CONCEPTS
    struct vehicle {
        std::string                make;
        int                        year = 0;
        std::vector<double>        pressures;
        std::optional<std::string> owner;
        friend error_code tag_invoke(simdjson::deserialize_tag, auto& v, vehicle& out)
        {
            ondemand::object object;
            error_code error;
            if ((error = v.get_object().get(object)) || (error = object["make"].get(out.make)) || (error = object["year"].get(out.year))
                || (error = object["pressures"].get(out.pressures))) {
                return error;
            }
            error = object["owner"].get(out.owner);
            return error == simdjson::NO_SUCH_FIELD ? simdjson::SUCCESS : error;
        }
    };
    void types()
    {
        content doc("{\"cars\":[{\"make\":\"A\",\"year\":1,\"pressures\":[1.5,2]},{\"make\":\"B\",\"year\":2,\"pressures\":[],\"owner\":\"C\"}],"
                    "\"map\":{\"x\":1,\"y\":2},\"none\":null,\"char\":\"z\"}");
        std::vector<vehicle> cars;
        std::map<std::string, int> map;
        std::optional<int> none = 1;
        char c = 0;
        CHECK(!doc["cars"].get(cars) && cars.size() == 2);
        CHECK(cars[0].make == "A" && cars[0].year == 1 && cars[0].pressures == std::vector<double>({ 1.5, 2 }) && !cars[0].owner);
        CHECK(cars[1].make == "B" && cars[1].year == 2 && cars[1].pressures.empty() && cars[1].owner == "C");
        CHECK(!doc["map"].get(map) && map.size() == 2 && map["x"] == 1 && map["y"] == 2);
        CHECK(!doc["none"].get(none) && !none);
        CHECK(!doc["char"].get(c) && c == 'z');
        CHECK(content("[1]").get<std::vector<std::string>>().error() == simdjson::INCORRECT_TYPE);

        /* Names known by the compiler */
        int x = 0, y = 0;
        const auto result = doc["map"].get_object().for_each<"x", "y">(x, [&](ondemand::value v) { y = (int)v.get_int64().value_unsafe(); });
        CHECK(!result.error && result.matched_count == 2 && x == 1 && y == 2);

#if SIMDJSON_SUPPORTS_RANGES
        ondemand::array array;
        int sum = 0;
        content list("[1,2,3,4]");
        CHECK(!list.get_array().get(array));
        for (int i : ondemand::get_range(array) | std::views::transform([](auto i) { return (int)i.get_int64().value_unsafe(); })) {
            sum += i;
        }
        CHECK(sum == 10);
#endif
    }
#endif
#undef CHECK
};
}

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
 * Dump of a content read with the On-Demand API of simdjson: types, values,
 * errors, results of the functions
 *
 * Included once per implementation, for comparing the simdjson compatibility
 * layer with simdjson or with a previous dump:
 * TEST_SIMDJSON    namespace of the implementation
 * TEST_NAMESPACE   namespace of the functions of this file
 *
 * "=!N" is an error, "=!!N" an error because the content is malformed. The dump
 * ends at the first error after which simdjson can not continue ("stop").
 */

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include <stdint.h>

namespace TEST_NAMESPACE
{

namespace ondemand = TEST_SIMDJSON::ondemand;
using TEST_SIMDJSON::error_code;
using TEST_SIMDJSON::simdjson_result;

/* Counts of the ways to read the same content */
enum {
    all_modes = 3,              /* All the functions are called for each value, the strings are read by another function in each mode */
    random_modes = 5            /* Random valid sequences of calls */
};

class dumper
{
public:
    std::string out;
    bool is_stopped;            /* After an error */

    /* is_all: all the functions may be called. It is not possible for comparing the implementations if the content is malformed: the functions which read all
     * an array or object find errors which simdjson does not always find with the elements, and simdjson 5.6.0 may crash when a field is searched from the start */
    dumper(unsigned mode, bool is_all_ = true) : is_stopped(false), is_all(is_all_), string_function(mode < all_modes ? mode : 0), random(mode < all_modes ? 0 : mode * 7919), depth(0), repeats(200), is_long(false), is_very_long(false), is_same_place(true), root(NULL), begin(NULL) {}

    void document(ondemand::document& doc, const char* data)
    {
        std::string_view token;
        root = &doc;
        begin = data;
        put("document");
        /* If a document is only a string or a number, simdjson has other results for the functions reading an integer if it has more than 20 characters, and for the ones
         * reading a floating-point number if it has more than 1082 characters: NUMBER_ERROR whatever is the type (has_long_number() is for the numbers) */
        if (doc.raw_json_token().get(token)) {
            token = std::string_view();
        }
        is_long = doc.type() == ondemand::json_type::string || token.size() > 20;
        is_very_long = token.size() > 1082;
        functions(doc);
        element(doc);
        is_long = is_very_long = false;
        if (!is_stopped) {
            if (doc.at_end()) {
                out += "end\n";
            }
            else {
                stop(TEST_SIMDJSON::TRAILING_CONTENT);
            }
        }
    }

    std::vector<std::string> pointers;  /* JSON pointers found */

    /* Names for the searches, found without the API: the random modes must do the same requests although the values are different */
    void find_names(const char* data, size_t size)
    {
        const char* const end = data + size;
        for (const char* p = data; p < end && names.size() < 16; p++) {
            if (*p == ':') {
                const char* last = p;
                while (last > data && last[-1] == ' ') {
                    last--;
                }
                const char* first = last - (last > data);
                while (first > data && first[-1] != '"' && last - first < 32) {
                    first--;
                }
                names.push_back(std::string(first, last > data ? last - 1 : last));
            }
        }
    }

    void lookup(ondemand::document& doc)
    {
        static const char* const others[] = { "", "/", "/0", "/a", "/-", "/00", "/01", "/1e0", "a", "/~", "/~2", "/a/b", "/0/0", "/18446744073709551616" };
        static const char* const paths[] = { "", "$", ".", "$.a", ".a", "[0]", "$[0]", "[0", "$.a.b", "$[0][0]", "$.a[0]", ".a.", "$['a']", "$[\"a\"]", "[0].a", "a", "$[-1]", "$[00]", "$..a" };
        static const char* const wildcards[] = { "$.*", "$[*]", "$[*].a", "$.*.*", "$[*][*]", "$.a[*].b", "$.*.a", "$.a.*.c", "$[0][*].id", "$.*[*].*", "$.a", "*", "$*", "$.*x", "$[*", "$.[*]", "$['*']", "$" };
        for (size_t i = 0; i < pointers.size(); i++) {
            pointer(doc, pointers[i]);
            pointer(doc, pointers[i] + "/0");
            pointer(doc, pointers[i] + "/absent");
        }
        for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
            pointer(doc, others[i]);
        }
        for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
            out += "path ";
            put_string(paths[i], std::strlen(paths[i]));
            found(doc.at_path(paths[i]));
        }
        for (size_t i = 0; i < sizeof(wildcards) / sizeof(wildcards[0]); i++) {
            out += "path ";
            put_string(wildcards[i], std::strlen(wildcards[i]));
            line("", doc.for_each_at_path_with_wildcard(wildcards[i], tokens(*this)));
            doc.rewind();
            out += '\n';
        }
    }
    struct tokens {
        dumper& d;
        tokens(dumper& d_) : d(d_) {}
        void operator()(ondemand::value v) const { d.line("token", v.raw_json_token()); }
    };

    /* Decision between several ones, always the first one in the modes with all the functions */
    unsigned choice(unsigned count)
    {
        if (!random) {
            return 0;
        }
        random = random * 1103515245U + 12345;
        return (random >> 16) % count;
    }

    void put(const char* s)
    {
        out.append(depth, ' ');
        out += s;
    }
    void line(const char* name, const std::string& value)
    {
        out += ' ';
        out += name;
        out += '=';
        out += value;
    }
    void line(const char* name, int64_t value)
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "%lld", (long long)value);
        line(name, std::string(buf));
    }
    void line(const char* name, uint64_t value)
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "%llu", (unsigned long long)value);
        line(name, std::string(buf));
    }
    void line(const char* name, double value)
    {
        char buf[64];
        snprintf(buf, sizeof(buf), "%.17g", value);
        line(name, std::string(buf));
    }
    void line(const char* name, bool value) { line(name, (int64_t)value); }
    void line(const char* name, float value) { line(name, (double)value); }
    void line(const char* name, uint32_t value) { line(name, (uint64_t)value); }
    void line(const char* name, int32_t value) { line(name, (int64_t)value); }
    void line(const char* name, uint16_t value) { line(name, (uint64_t)value); }
    void line(const char* name, int16_t value) { line(name, (int64_t)value); }
    void line(const char* name, uint8_t value) { line(name, (uint64_t)value); }
    void line(const char* name, int8_t value) { line(name, (int64_t)value); }
    void line(const char* name, std::string_view value)
    {
        line(name, std::string());
        put_string(value.data(), value.size());
    }
    void line(const char* name, const char* value) { line(name, (int64_t)(value - begin)); }
    void line(const char* name, ondemand::number_type value) { line(name, (int64_t)value); }
    void line(const char* name, ondemand::json_type value) { line(name, (int64_t)value); }
    void line(const char* name, const ondemand::number& value)
    {
        line(name, value.get_number_type());
        line("", value.is_double() ? value.get_double() : value.as_double());
        line("", value.is_double() ? 0 : value.is_int64() ? (uint64_t)value.get_int64() : value.get_uint64());
    }
    void line(const char* name, error_code error, bool is_malformed = false) /* Also SUCCESS */
    {
        line(name, std::string(is_malformed ? "!!" : "!"));
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", (int)error);
        out += buf;
    }
    template<typename T> bool line(const char* name, simdjson_result<T> result, bool is_expected = false)
    {
        T value;
        const error_code error = std::move(result).get(value);
        if (error) {
            line(name, error, is_expected);
            return false;
        }
        line(name, value);
        return true;
    }
    /* Start and hash of the long strings */
    void put_string(const char* s, size_t len)
    {
        const size_t max = len > 80 ? 60 : len;
        out += '"';
        for (size_t i = 0; i < max; i++) {
            const unsigned char c = (unsigned char)s[i];
            if (c == '\\' || c == '"') {
                out += '\\';
                out += (char)c;
            }
            else if (c < 0x20 || c >= 0x7F) {
                char buf[8];
                snprintf(buf, sizeof(buf), "\\x%02X", c);
                out += buf;
            }
            else {
                out += (char)c;
            }
        }
        out += '"';
        if (max != len) {
            uint32_t hash = 2166136261U;
            for (size_t i = max; i < len; i++) {
                hash = (hash ^ (unsigned char)s[i]) * 16777619U;
            }
            char buf[48];
            snprintf(buf, sizeof(buf), "+%u(%08X)", (unsigned)(len - max), (unsigned)hash);
            out += buf;
        }
    }

private:
    const bool is_all;
    const unsigned string_function;
    uint32_t random;
    size_t depth;
    unsigned repeats;           /* Limit of values read several times, else the time would be exponential */
    bool is_long, is_very_long;
    bool is_same_place;         /* The implementations have the same current place: not after a field not found in any order, nor after get_number() */
    const ondemand::document* root;
    const char* begin;
    std::vector<std::string> names;
    std::string current;        /* JSON pointer of the current value */

    void place(bool is_same = true)
    {
        is_same_place = is_same;
        if (is_same) {
            line("depth", root->current_depth());
            line("at", root->current_location());
        }
        out += '\n';
    }
    void stop(error_code error)
    {
        line("stop", error, true);
        out += '\n';
        is_stopped = true;
    }

    template<typename V> void string(V& v, unsigned which, bool is_expected)
    {
        std::string s;
        error_code error;
        switch (which) {
        case 0: line("string", v.get_string(), is_expected); break;
        case 1: line("replaced", v.get_string(true), is_expected); break;
        case 2: line("wobbly", v.get_wobbly_string(), is_expected); break;
        default:
            error = v.get_string(s);
            if (error) {
                line("std", error, is_expected);
            }
            else {
                line("std", std::string_view(s));
            }
        }
    }

    /* Functions which do not read the value */
    template<typename V> void functions(V& v)
    {
        line("type", v.type());
        line("scalar", v.is_scalar());
        line("is_string", v.is_string());
        line("token", simdjson_result<std::string_view>(v.raw_json_token()));
        line("negative", v.is_negative());
        line("depth", v.current_depth());
        if (!is_long) {
            line("integer", v.is_integer());
            line("number_type", v.get_number_type());
        }
    }

    /* A function for another type of value does not change the current place */
    template<typename V> void wrong_types(V& v, ondemand::json_type type)
    {
        if (type != ondemand::json_type::array) {
            ondemand::array a;
            line("array", v.get_array().get(a));
        }
        if (type != ondemand::json_type::object) {
            ondemand::object o;
            line("object", v.get_object().get(o));
        }
        if (type != ondemand::json_type::string) {
            string(v, string_function, false);
            if (!is_very_long) {
                line("double_in_string", v.get_double_in_string());
            }
        }
        if (type != ondemand::json_type::number) {
            if (!is_very_long) {
                line("double", v.get_double());
            }
            if (!is_long) {
                line("int64", v.get_int64());
                line("uint64", v.get_uint64());
            }
            line("number", v.get_number());
        }
        if (type != ondemand::json_type::boolean) {
            line("bool", v.get_bool());
        }
        if (type != ondemand::json_type::null) {
            line("null", v.is_null());
        }
    }

    template<typename V> void number(V& v, unsigned which)
    {
        switch (which) {
        case 0: line("number", v.get_number(), true); break;
        case 1: line("double", v.get_double(), true); break;
        case 2: line("int64", v.get_int64()); break;
        case 3: line("uint64", v.get_uint64()); break;
        case 4: line("float", v.get_float(), true); break;
        case 5: line("int32", v.get_int32()); line("int16", v.get_int16()); line("int8", v.get_int8()); break;
        default: line("uint32", v.get_uint32()); line("uint16", v.get_uint16()); line("uint8", v.get_uint8());
        }
    }

    template<typename V> void in_string(V& v, unsigned which)
    {
        if (is_very_long && (which == 0 || which == 3)) {
            return;
        }
        switch (which) {
        case 0: line("double", v.get_double_in_string()); break;
        case 1: line("int64", v.get_int64_in_string()); break;
        case 2: line("uint64", v.get_uint64_in_string()); break;
        default: line("float", v.get_float_in_string());
        }
    }

    /* A document which is only a scalar is checked up to its end by each function */
    template<typename V> void scalar(V& v, ondemand::json_type type)
    {
        if (type == ondemand::json_type::number) {
            if (random) {
                const unsigned which = choice(7);
                number(v, which);
                place(which != 0);
                return;
            }
            for (unsigned i = 0; i < 7; i++) {
                number(v, i);
            }
        }
        else if (type == ondemand::json_type::string) {
            if (random) {
                if (!choice(8)) {
                    in_string(v, choice(4));
                }
                string(v, choice(4), true);
                place();
                return;
            }
            ondemand::raw_json_string raw;
            const error_code error = v.get_raw_json_string().get(raw);
            line("raw", error, error != TEST_SIMDJSON::SUCCESS);
            for (unsigned i = 0; i < 4; i++) {
                in_string(v, i);
            }
            string(v, string_function, true);
        }
        else if (type == ondemand::json_type::boolean) {
            line("bool", v.get_bool(), true);
        }
        else if (type == ondemand::json_type::null) {
            line("null", v.is_null(), true);
        }
        else {
            line("unknown", v.get_bool(), true);
        }
        place();
    }

    template<typename V> void element(V& v)
    {
        ondemand::json_type type;
        const error_code error = v.type().get(type);
        if (error) {
            stop(error);
            return;
        }
        if (!random || !choice(6)) {
            wrong_types(v, type);
        }
        if (type == ondemand::json_type::array) {
            ondemand::array a;
            const error_code e = v.get_array().get(a);
            if (e) {
                stop(e);
                return;
            }
            array(a);
        }
        else if (type == ondemand::json_type::object) {
            ondemand::object o;
            const error_code e = v.get_object().get(o);
            if (e) {
                stop(e);
                return;
            }
            object(o);
        }
        else {
            scalar(v, type);
        }
    }

    void value(ondemand::value v, const std::string& name)
    {
        const size_t size = current.size();
        current += '/';
        for (size_t i = 0; i < name.size(); i++) {
            if (name[i] == '~' || name[i] == '/') {
                current += '~';
                current += name[i] == '~' ? '0' : '1';
            }
            else {
                current += name[i];
            }
        }
        if (!random && pointers.size() < 64) {
            pointers.push_back(current);
        }
        depth++;
        if (!random) {
            functions(v);
        }
        switch (choice(is_all ? 8 : 20)) {
        case 1: /* Not read */
            out += " skipped\n";
            break;
        case 2:
            if (!line("raw_json", v.raw_json(), true)) {
                is_stopped = true;
            }
            out += '\n';
            break;
        default:
            element(v);
        }
        depth--;
        current.resize(size);
    }

    void array(ondemand::array& a)
    {
        if (is_all && (!random || !choice(4))) {
            size_t count = 0;
            bool is_empty = false;
            error_code error = a.count_elements().get(count);
            if (error) {
                stop(error);
                return;
            }
            line("count", (uint64_t)count);
            error = a.is_empty().get(is_empty);
            if (error) {
                stop(error);
                return;
            }
            line("empty", is_empty);
        }
        if (is_all && (!random || !choice(8))) {
            if (!line("raw_json", a.raw_json(), true)) {
                is_stopped = true;
                out += '\n';
                return;
            }
            bool is_not_empty = false;
            const error_code error = a.reset().get(is_not_empty);
            if (error) {
                stop(error);
                return;
            }
            line("reset", is_not_empty);
        }
        out += " [\n";
        for (unsigned turn = 0; ; turn++) {
            const unsigned end = choice(4) == 1 ? choice(4) : ~0U;
            unsigned i = 0;
            for (auto item : a) {
                ondemand::value v;
                const error_code error = item.get(v);
                char buf[16];
                if (i == end) {
                    put("break\n");
                    break;
                }
                snprintf(buf, sizeof(buf), "%u", i++);
                put(buf);
                if (error) {
                    stop(error);
                    return;
                }
                value(v, buf);
                if (is_stopped) {
                    return;
                }
            }
            if (!random || turn || choice(8) || !repeats) {
                break;
            }
            repeats--;
            put("again\n");
            bool is_not_empty;
            const error_code error = a.reset().get(is_not_empty);
            if (error) {
                stop(error);
                return;
            }
        }
        put("]");
        place();
    }

    void object(ondemand::object& o)
    {
        if (is_all && (!random || !choice(4))) {
            size_t count = 0;
            bool is_empty = false;
            error_code error = o.count_fields().get(count);
            if (error) {
                stop(error);
                return;
            }
            line("count", (uint64_t)count);
            error = o.is_empty().get(is_empty);
            if (error) {
                stop(error);
                return;
            }
            line("empty", is_empty);
        }
        if (is_all && (!random || !choice(8))) {
            if (!line("raw_json", o.raw_json(), true)) {
                is_stopped = true;
                out += '\n';
                return;
            }
            bool is_not_empty = false;
            const error_code error = o.reset().get(is_not_empty);
            if (error) {
                stop(error);
                return;
            }
            line("reset", is_not_empty);
        }
        out += " {\n";
        if (random && !names.empty() && !choice(2)) {
            find(o);
            return;
        }
        for (unsigned turn = 0; ; turn++) {
            const unsigned end = choice(4) == 1 ? choice(4) : ~0U;
            unsigned i = 0;
            for (auto item : o) {
                ondemand::field f;
                const error_code error = std::move(item).get(f);
                if (i++ == end) {
                    put("break\n");
                    break;
                }
                put("");
                if (error) {
                    stop(error);
                    return;
                }
                line("key", f.escaped_key());
                std::string name(f.escaped_key().data(), f.escaped_key().size());
                if (!random) {
                    line("token", f.key_raw_json_token());
                }
                if (!random || !choice(3)) {
                    std::string_view s;
                    const error_code e = f.unescaped_key(string_function == 1).get(s);
                    if (e) {
                        line("unescaped", e, true);
                    }
                    else {
                        line("unescaped", s);
                        name.assign(s.data(), s.size());
                    }
                }
                value(f.value(), name);
                if (is_stopped) {
                    return;
                }
            }
            if (!random || turn || choice(8) || !repeats) {
                break;
            }
            repeats--;
            put("again\n");
            bool is_not_empty;
            const error_code error = o.reset().get(is_not_empty);
            if (error) {
                stop(error);
                return;
            }
        }
        put("}");
        place();
    }

    void find(ondemand::object& o)
    {
        for (unsigned i = choice(6); i && repeats; i--) {
            repeats--;
            const std::string& name = choice(8) ? names[choice((unsigned)names.size())] : "absent";
            ondemand::value v;
            error_code error;
            put("find ");
            put_string(name.data(), name.size());
            const bool is_unordered = is_all && choice(3);
            if (is_unordered) {
                error = o[name].get(v);
            }
            else {
                out += " in order";
                error = o.find_field(name).get(v);
            }
            if (error) {
                if (error != TEST_SIMDJSON::NO_SUCH_FIELD) {
                    stop(error);
                    return;
                }
                line("", error);
                place(!is_unordered);
                continue;
            }
            value(v, name);
            if (is_stopped) {
                return;
            }
        }
        put("}");
        place(is_same_place);
    }

    void found(simdjson_result<ondemand::value> result)
    {
        ondemand::value v;
        const error_code error = result.get(v);
        if (error) {
            line("", error);
        }
        else {
            line("token", v.raw_json_token());
        }
        out += '\n';
    }
    void pointer(ondemand::document& doc, const std::string& s)
    {
        out += "pointer ";
        put_string(s.data(), s.size());
        found(doc.at_pointer(s));
    }
};

/* Events of visit() */
struct visitor
{
    std::string out;
    const char* begin;

    visitor(const char* data) : begin(data) {}

    error_code event(const char* s) { out += s; return TEST_SIMDJSON::SUCCESS; }
    error_code event(char c, uint32_t n)
    {
        char buf[16];
        snprintf(buf, sizeof(buf), "%c%u", c, (unsigned)n);
        return event(buf);
    }
    template<typename T> error_code event(const char* name, T value)
    {
        dumper d(0);
        d.line(name, value);
        return event(d.out.c_str());
    }
    template<typename T> error_code number(T value, const char* raw)
    {
        event("", value);
        return event("@", (uint64_t)(raw - begin));
    }
    error_code on_object_start() { return event("{"); }
    error_code on_object_end(uint32_t n) { return event('}', n); }
    error_code on_array_start() { return event("["); }
    error_code on_array_end(uint32_t n) { return event(']', n); }
    error_code on_key(std::string_view s) { return event("key", s); }
    error_code on_string(std::string_view s) { return event("string", s); }
    error_code on_int64(int64_t x, const char* raw) { return number(x, raw); }
    error_code on_uint64(uint64_t x, const char* raw) { return number(x, raw); }
    error_code on_double(double x, const char* raw) { return number(x, raw); }
    error_code on_bool(bool x) { return event("bool", x); }
    error_code on_null() { return event(" null"); }
};

/* A content must be followed by capacity - size readable bytes */
inline error_code open(ondemand::parser& parser, ondemand::document& doc, const char* data, size_t size, size_t capacity)
{
    const error_code error = parser.allocate(size * 16 + 1024); /* Strings are read several times */
    return error ? error : parser.iterate(data, size, capacity).get(doc);
}

/* Values read with the functions of the API, see all_modes and random_modes */
inline std::string dump(const char* data, size_t size, size_t capacity, unsigned mode, bool is_all)
{
    ondemand::parser parser;
    ondemand::document doc;
    dumper d(mode, is_all);
    const error_code error = open(parser, doc, data, size, capacity);
    if (error) {
        d.line("iterate", error, true);
        d.out += '\n';
        return d.out;
    }
    d.find_names(data, size);
    d.document(doc, data);
    return d.out;
}

/* Error of validate(). out: events of visit(), then the values found with JSON pointers and paths if the content is valid */
inline error_code check(const char* data, size_t size, size_t capacity, std::string& out)
{
    ondemand::parser parser;
    ondemand::document doc;
    visitor v(data);
    error_code error = open(parser, doc, data, size, capacity);
    if (error) {
        return error;
    }
    error = doc.validate();
    doc.rewind();
    const error_code visit_error = doc.visit(v);
    out = v.out;
    if (visit_error) {
        dumper d(0);
        d.line("visit", visit_error, true);
        out += d.out;
    }
    out += '\n';
    if (!error) {
        dumper first(0), d(0);
        doc.rewind();
        first.document(doc, data);
        d.pointers = first.pointers;
        d.lookup(doc);
        out += d.out;
    }
    return error;
}

/* Documents of a stream. data must be followed by padding readable bytes */
inline std::string dump_stream(const char* data, size_t size, size_t batch_size, TEST_SIMDJSON::stream_format format)
{
    ondemand::parser parser;
    ondemand::document_stream documents;
    dumper d(0);
    error_code error = parser.iterate_many(data, size, batch_size, format).get(documents);
    if (error) {
        d.line("iterate_many", error, true);
        return d.out;
    }
    for (auto i = documents.begin(); i != documents.end(); ++i) {
        ondemand::document_reference doc;
        error = (*i).get(doc);
        if (error) {
            d.line("document", error, true);
            break;
        }
        d.line("at", (uint64_t)i.current_index());
        d.line("source", i.source());
        d.line("type", doc.type());
        d.line("error", doc.validate());
        doc.rewind();
        d.line("text", TEST_SIMDJSON::to_json_string(doc));
        d.out += '\n';
    }
    d.line("truncated", (uint64_t)documents.truncated_bytes());
    d.out += '\n';
    return d.out;
}

/* Functions which do not read the values, and streams made of this content if it is valid. padding: count of readable bytes after the contents */
inline std::string dump_tools(const std::string& data, bool is_valid, size_t padding)
{
    dumper d(0);
    std::vector<char> in(data.begin(), data.end()), out(data.size()); /* Exact sizes, so the sanitizers detect what is out of them */
    size_t size = 0;
    const error_code minify_error = TEST_SIMDJSON::minify(in.data(), in.size(), out.data(), size);
    if (minify_error && TEST_SIMDJSON::get_active_implementation()->name() == "fallback") {
        size = 0; /* Not set to 0 by the version of simdjson without SIMD (e.g. with a 32-bit program), unlike its other versions */
    }
    d.line("minify", minify_error);
    d.put_string(out.data(), size);
    d.line("comments", TEST_SIMDJSON::strip_comments(in.data(), out.data(), in.size()));
    d.put_string(out.data(), out.size());
    d.line("utf8", TEST_SIMDJSON::validate_utf8(in.data(), in.size()));
    d.out += '\n';
    if (is_valid) {
        const std::string document = data.compare(0, 3, "\xEF\xBB\xBF") ? data : data.substr(3);
        const struct {
            TEST_SIMDJSON::stream_format format;
            std::string                  text;
        } streams[] = {
            { TEST_SIMDJSON::stream_format::whitespace_delimited, data },
            { TEST_SIMDJSON::stream_format::whitespace_delimited, data + '\n' + document + " 1 \"a\" [2]{}" + document + ' ' },
            { TEST_SIMDJSON::stream_format::comma_delimited, document + ',' + document + " , true,[2],{}\n,\"a\"," + document },
            { TEST_SIMDJSON::stream_format::comma_delimited_array, " [" + document + ',' + document + " , 1, null]\n" },
            { TEST_SIMDJSON::stream_format::json_sequence, '\x1E' + document + "\n\x1E" + document + "\n\x1E[1]\n\x1E{}\n" },
            { TEST_SIMDJSON::stream_format::whitespace_delimited, document + " [1,\"]\"" }
        };
        for (size_t i = 0; i < sizeof(streams) / sizeof(streams[0]); i++) {
            std::vector<char> text(streams[i].text.begin(), streams[i].text.end());
            text.resize(text.size() + padding, ' ');
            d.out += dump_stream(text.data(), text.size() - padding, text.size() + 64, streams[i].format);
        }
    }
    return d.out;
}
}

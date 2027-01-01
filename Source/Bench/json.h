/* Same interface for each compared JSON parser. All the numbers are converted to double */
#pragma once
#include "common.h"

/* Content for the benchmark, and what must be read from it */
static std::string generate(generator& Generator, size_t Size, sink& Read, sink& Find)
{
    std::string Out = "{\n  \"books\": [";
    Out.reserve(Size + 2000); /* Not twice the size in memory */
    const auto random = [&](unsigned Max) { return Generator.random(Max); };
    const auto text = [&](unsigned Count) { return Generator.words(Count, 30, " \"", "\n"); };
    const auto name = [&](const char* Before, const char* Name) {
        Read.add('K', Name);
        Out += std::string(Before) + '"' + Name + "\": ";
    };
    const auto string = [&](const std::string& Text) {
        Read.add('S', Text);
        Out += '"';
        for (char c : Text)
            c == '"' ? Out += "\\\"" : c == '\n' ? Out += "\\n" : Out += c;
        Out += '"';
    };
    const auto number = [&](unsigned Value, bool Half) {
        Read.number(Value + (Half ? 0.5 : 0));
        Out += std::to_string(Value) + (Half ? ".5" : "");
    };
    Read.add('{');
    Read.add('K', "books");
    Read.add('[');
    unsigned Id = 0;
    do
    {
        Out += Id ? ",\n    {\n" : "\n    {\n";
        Read.add('{');
        name("      ", "id"); number(++Id, false);
        name(",\n      ", "lang"); string("en");
        name(",\n      ", "available"); Read.add('t'); Out += "true";
        name(",\n      ", "title"); string(text(2 + random(5)));
        name(",\n      ", "author"); string(text(2));
        name(",\n      ", "year"); number(1900 + random(125), false);
        name(",\n      ", "price"); number(random(100), true);
        name(",\n      ", "tags"); Read.add('['); Out += "[";
        for (unsigned i = random(4) + 1; i; i--)
        {
            string(text(1));
            if (i > 1)
                Out += ", ";
        }
        Read.add(']'); Out += "]";
        name(",\n      ", "summary"); string(text(10 + random(40)));
        Read.add('}'); Out += "\n    }";
    }
    while (Out.size() + 100 < Size);
    Read.add(']'); Out += "\n  ],\n";
    name("  ", "info"); Read.add('{'); Out += "{\n";
    name("    ", "count"); number(Id, false);
    name(",\n    ", "title"); string("Books \"and\" more");
    Find.add('S', "Books \"and\" more");
    Read.add('}'); Read.add('}'); Out += "\n  }\n}\n";
    return Out;
}

static std::string generate_other(generator& Generator, int Kind, size_t Size, sink& Read)
{
    std::string Out = "[";
    const auto number = [&](const std::string& Text) {
        Read.number(strtod(Text.c_str(), NULL));
        Out += Text;
    };
    const auto decimal = [&]() {
        const std::string Fraction = std::to_string(1000000 + Generator.random(1000000));
        return std::to_string((int)Generator.random(360) - 180) + '.' + Fraction.substr(1);
    };
    const auto name = [&](const char* Before, const char* Name) {
        Read.add('K', Name);
        Out += std::string(Before) + '"' + Name + "\":";
    };
    Read.add('[');
    for (unsigned Id = 1; Out.size() < Size; Id++)
    {
        if (Id > 1)
            Out += Id % 8 ? "," : ",\n";
        switch (Kind)
        {
            case content_small:
            {
                const bool Visible = Generator.random(2) != 0;
                Read.add('{');
                name("{", "id"); number(std::to_string(Id));
                name(",", "name");
                const std::string Name = Generator.words(1, 1, "", "");
                Read.add('S', Name);
                Out += '"' + Name + '"';
                name(",", "x"); number(std::to_string(Generator.random(1000)) + ".25");
                name(",", "visible"); Read.boolean(Visible); Out += Visible ? "true" : "false";
                Read.add('}');
                Out += '}';
                break;
            }
            case content_long:
            {
                const std::string Text = Generator.words(50 + Generator.random(200), 100, " \"", "\n");
                Read.add('S', Text);
                Out += '"';
                for (char c : Text)
                    c == '"' ? Out += "\\\"" : c == '\n' ? Out += "\\n" : Out += c;
                Out += '"';
                break;
            }
            default: number(Generator.random(4) ? decimal() : std::to_string(Generator.random(100000)));
        }
    }
    Read.add(']');
    return Out + "]\n";
}

#if WITH(0)
#include "tfsjson/tfsjson.h"
namespace lib0
{
    static buffer Buffer;
    /* Not inline, so the usual case is without function call, as with the other libraries */
    static NOINLINE void add_encoded(sink& Sink, char Type, const tfsjson_string& Value)
    {
        char* const Data = Buffer.reserve((size_t)Value.len + 64);
        Sink.add(Type, std::string_view(Data, (size_t)tfsjson_decode_buffer(Data, Value.len + 64, &Value)));
    }
    static void add(sink& Sink, char Type, const tfsjson_string& Value)
    {
        if (Value.flags & TFSJSON_ENCODED)
            add_encoded(Sink, Type, Value);
        else
            Sink.add(Type, std::string_view(Value.buf, (size_t)Value.len));
    }
    /* Return false if the content is truncated or refused */
    static bool level(tfsjson_parser& P, sink& Sink, int Depth)
    {
        tfsjson_string Name, Value;
        int Result;
        while (!(Result = tfsjson_next(&P, &Name)))
        {
            if (Name.buf)
                add(Sink, 'K', Name);
            const tfsjson_type_t Type = tfsjson_type(&Name);
            if (Type == TFSJSON_OBJECT || Type == TFSJSON_ARRAY)
            {
                Sink.add(Type == TFSJSON_OBJECT ? '{' : '[');
                if (Depth < Depth_Max && !tfsjson_enter(&P) && !level(P, Sink, Depth + 1))
                    return false;
                Sink.add(Type == TFSJSON_OBJECT ? '}' : ']');
                continue;
            }
            if (tfsjson_value(&P, &Value))
                return false;
            if (Type == TFSJSON_STRING)
                add(Sink, 'S', Value);
            else if (Type == TFSJSON_NUMBER)
            {
                double Number = 0;
                if (tfsjson_to_double(&Value, &Number))
                    return false;
                Sink.number(Number);
            }
            else if (Type == TFSJSON_BOOLEAN)
            {
                int Boolean = 0;
                if (tfsjson_to_bool(&Value, &Boolean))
                    return false;
                Sink.boolean(Boolean);
            }
            else
                Sink.add('n');
        }
        return Result == TFSJSON_END && (Name.buf || (!Depth && !P.len)); /* No closing bracket: refused */
    }
    static bool read(const content& Content, sink& Sink)
    {
        tfsjson_parser P;
        if (tfsjson_init(&P, Content.Data, Content.Size, 0))
            return false;
        tfsjson_finish(&P);
        return level(P, Sink, 0);
    }
    static bool find(const content& Content, sink& Sink)
    {
        tfsjson_parser P;
        tfsjson_string Name, Value;
        if (tfsjson_init(&P, Content.Data, Content.Size, 0))
            return false;
        tfsjson_finish(&P);
        if (tfsjson_next(&P, &Name) || tfsjson_enter(&P))
            return false;
        while (!tfsjson_next(&P, &Name))
        {
            if (!tfsjson_equal(Name, "info") || tfsjson_enter(&P))
                continue;
            while (!tfsjson_next(&P, &Name))
                if (tfsjson_equal(Name, "title") && !tfsjson_value(&P, &Value))
                {
                    add(Sink, 'S', Value);
                    return true;
                }
        }
        return false;
    }
    static const library Library = { "**tfsjson, C**", read, find };
}
#endif

#if WITH(1)
#include "tfsjson/tfsjson.h"
namespace lib1
{
    static tfsjson::buffer Decoded; /* Memory is kept between the calls, as with C */
    /* Parent is the document or an element */
    template<typename T>
    static void level(T& Parent, sink& Sink, int Depth)
    {
        for (const auto& Element : Parent)
        {
            if (Element.name())
                Sink.add('K', Element.name().view(Decoded));
            const tfsjson_type_t Type = Element.type();
            if (Type == TFSJSON_OBJECT || Type == TFSJSON_ARRAY)
            {
                Sink.add(Type == TFSJSON_OBJECT ? '{' : '[');
                if (Depth < Depth_Max)
                    level(Element, Sink, Depth + 1);
                Sink.add(Type == TFSJSON_OBJECT ? '}' : ']');
            }
            else if (Type == TFSJSON_STRING)
                Sink.add('S', Element.value().view(Decoded));
            else if (Type == TFSJSON_NUMBER)
                Sink.number(Element.value().template get<double>());
            else if (Type == TFSJSON_BOOLEAN)
                Sink.boolean(Element.value().template get<bool>());
            else
                Sink.add('n');
        }
    }
    static bool read(const content& Content, sink& Sink)
    {
        tfsjson::document Document(Content.Data, Content.Size);
        level(Document, Sink, 0);
        return Document.is_complete();
    }
    static bool find(const content& Content, sink& Sink)
    {
        tfsjson::document Document(Content.Data, Content.Size);
        tfsjson::buffer Decoded;
        for (const auto& Root : Document)
            for (const auto& Info : Root)
                if (Info.name() == "info")
                    for (const auto& Field : Info)
                        if (Field.name() == "title")
                        {
                            Sink.add('S', Field.value().view(Decoded));
                            return true;
                        }
        return false;
    }
    static const library Library = { "**tfsjson, C++**", read, find };
}
#endif

#if WITH(2)
#define JSMN_STATIC
#define JSMN_STRICT
#define JSMN_PARENT_LINKS /* Without it, the time is not linear */
#include "jsmn/jsmn.h"
namespace lib2
{
    /* Only the position of the tokens is provided: strings are decoded and numbers are converted by this program */
    static buffer Buffer;
    static std::string_view decode(const char* In, size_t Size)
    {
        char* const Data = Buffer.reserve(Size);
        if (!memchr(In, '\\', Size))
        {
            memcpy(Data, In, Size);
            return std::string_view(Data, Size);
        }
        const auto hex = [](const char* s) { char Hex[5] = { s[0], s[1], s[2], s[3], 0 }; return (unsigned)strtoul(Hex, NULL, 16); };
        char* Out = Data;
        for (const char* End = In + Size; In < End; In++)
        {
            if (*In != '\\')
            {
                *Out++ = *In;
                continue;
            }
            switch (*++In)
            {
                case 'n': *Out++ = '\n'; break;
                case 't': *Out++ = '\t'; break;
                case 'r': *Out++ = '\r'; break;
                case 'b': *Out++ = '\b'; break;
                case 'f': *Out++ = '\f'; break;
                case 'u':
                {
                    unsigned c = hex(In + 1);
                    In += 4;
                    if (c >= 0xD800 && c < 0xDC00 && End - In > 6 && In[1] == '\\' && In[2] == 'u')
                    {
                        c = 0x10000 + ((c - 0xD800) << 10) + (hex(In + 3) - 0xDC00);
                        In += 6;
                    }
                    if (c < 0x80)
                        *Out++ = (char)c;
                    else
                    {
                        if (c < 0x800)
                            *Out++ = (char)(0xC0 | (c >> 6));
                        else
                        {
                            if (c < 0x10000)
                                *Out++ = (char)(0xE0 | (c >> 12));
                            else
                            {
                                *Out++ = (char)(0xF0 | (c >> 18));
                                *Out++ = (char)(0x80 | ((c >> 12) & 0x3F));
                            }
                            *Out++ = (char)(0x80 | ((c >> 6) & 0x3F));
                        }
                        *Out++ = (char)(0x80 | (c & 0x3F));
                    }
                    break;
                }
                default: *Out++ = *In;
            }
        }
        return std::string_view(Data, (size_t)(Out - Data));
    }
    static std::vector<jsmntok_t> parse(const content& Content)
    {
        std::vector<jsmntok_t> Tokens;
        jsmn_parser Parser;
        jsmn_init(&Parser);
        const int Count = jsmn_parse(&Parser, Content.Data, Content.Size, NULL, 0);
        if (Count <= 0)
            return Tokens;
        Tokens.resize((size_t)Count);
        jsmn_init(&Parser);
        if (jsmn_parse(&Parser, Content.Data, Content.Size, Tokens.data(), (unsigned)Count) < 0)
            Tokens.clear();
        return Tokens;
    }
    /* Return the token after the value */
    static const jsmntok_t* level(const char* Data, const jsmntok_t* T, sink& Sink, int Depth)
    {
        const char* const Value = Data + T->start;
        const size_t Size = (size_t)(T->end - T->start);
        const jsmntok_t* const Token = T++;
        switch (Token->type)
        {
            case JSMN_OBJECT:
            case JSMN_ARRAY:
                Sink.add(*Value);
                if (Depth < Depth_Max)
                    for (int i = 0; i < Token->size; i++)
                    {
                        if (Token->type == JSMN_OBJECT)
                        {
                            Sink.add('K', decode(Data + T->start, (size_t)(T->end - T->start)));
                            if (!T++->size)
                                continue;
                        }
                        T = level(Data, T, Sink, Depth + 1);
                    }
                Sink.add(Token->type == JSMN_OBJECT ? '}' : ']');
                break;
            case JSMN_STRING: Sink.add('S', decode(Value, Size)); break;
            default:
                if (*Value == '-' || (*Value >= '0' && *Value <= '9'))
                    Sink.number(strtod(Value, NULL));
                else
                    Sink.add(*Value);
        }
        return T;
    }
    static bool read(const content& Content, sink& Sink)
    {
        const std::vector<jsmntok_t> Tokens = parse(Content);
        if (Tokens.empty())
            return false;
        level(Content.Data, Tokens.data(), Sink, 0);
        return true;
    }
    static bool find(const content& Content, sink& Sink)
    {
        /* Members of the root, then of info: the parent of a name is the object, the one of a value is the name */
        const std::vector<jsmntok_t> Tokens = parse(Content);
        const auto is = [&](size_t i, int Parent, const char* Name) {
            return Tokens[i].parent == Parent && Tokens[i].type == JSMN_STRING && std::string_view(Content.Data + Tokens[i].start, (size_t)(Tokens[i].end - Tokens[i].start)) == Name; };
        size_t i = 1;
        while (i < Tokens.size() && !is(i, 0, "info"))
            i++;
        const int Info = (int)++i;
        while (i < Tokens.size() && !is(i, Info, "title"))
            i++;
        if (++i >= Tokens.size())
            return false;
        Sink.add('S', decode(Content.Data + Tokens[i].start, (size_t)(Tokens[i].end - Tokens[i].start)));
        return true;
    }
    static const library Library = { "jsmn", read, find };
}
#endif

#if WITH(3)
#include "cjson/cJSON.h"
namespace lib3
{
    static void level(const cJSON* Parent, sink& Sink, int Depth);
    static INLINE void item(const cJSON* Item, sink& Sink, int Depth)
    {
        switch (Item->type & 0xFF)
        {
            case cJSON_String: Sink.add('S', Item->valuestring); break;
            case cJSON_Number: Sink.number(Item->valuedouble); break;
            case cJSON_True:
            case cJSON_False: Sink.boolean((Item->type & 0xFF) == cJSON_True); break;
            case cJSON_NULL: Sink.add('n'); break;
            default: level(Item, Sink, Depth);
        }
    }
    static void level(const cJSON* Parent, sink& Sink, int Depth)
    {
        const bool Is_Object = cJSON_IsObject(Parent);
        Sink.add(Is_Object ? '{' : '[');
        if (Depth < Depth_Max)
            for (const cJSON* Child = Parent->child; Child; Child = Child->next)
            {
                if (Is_Object)
                    Sink.add('K', Child->string);
                item(Child, Sink, Depth + 1);
            }
        Sink.add(Is_Object ? '}' : ']');
    }
    static bool read(const content& Content, sink& Sink)
    {
        cJSON* const Root = cJSON_ParseWithLength(Content.Data, Content.Size);
        if (!Root)
            return false;
        item(Root, Sink, 0);
        cJSON_Delete(Root);
        return true;
    }
    static bool find(const content& Content, sink& Sink)
    {
        cJSON* const Root = cJSON_ParseWithLength(Content.Data, Content.Size);
        const char* const Value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(Root, "info"), "title"));
        if (Value)
            Sink.add('S', Value);
        cJSON_Delete(Root);
        return Value != NULL;
    }
    static const library Library = { "cJSON", read, find };
}
#endif

#if WITH(4) || WITH(5) || WITH(6) || WITH(7)
#if defined(__SSE2__)
    #define RAPIDJSON_SSE2 /* Options for using the instructions available with all the x86-64 or ARM64 processors */
#elif defined(__ARM_NEON)
    #define RAPIDJSON_NEON
#endif
#include "rapidjson/include/rapidjson/document.h"
#include "rapidjson/include/rapidjson/memorystream.h"
#include "rapidjson/include/rapidjson/reader.h"
#endif
#if WITH(4) || WITH(5)
namespace rapidjson_common
{
    static void level(const rapidjson::Value& Parent, sink& Sink, int Depth);
    static INLINE void item(const rapidjson::Value& Value, sink& Sink, int Depth)
    {
        switch (Value.GetType())
        {
            case rapidjson::kStringType: Sink.add('S', std::string_view(Value.GetString(), Value.GetStringLength())); break;
            case rapidjson::kNumberType: Sink.number(Value.GetDouble()); break;
            case rapidjson::kTrueType:
            case rapidjson::kFalseType: Sink.boolean(Value.GetBool()); break;
            case rapidjson::kNullType: Sink.add('n'); break;
            default: level(Value, Sink, Depth);
        }
    }
    static void level(const rapidjson::Value& Parent, sink& Sink, int Depth)
    {
        if (Parent.IsObject())
        {
            Sink.add('{');
            if (Depth < Depth_Max)
                for (const auto& Member : Parent.GetObject())
                {
                    Sink.add('K', std::string_view(Member.name.GetString(), Member.name.GetStringLength()));
                    item(Member.value, Sink, Depth + 1);
                }
            Sink.add('}');
            return;
        }
        Sink.add('[');
        if (Depth < Depth_Max)
            for (const auto& Item : Parent.GetArray())
                item(Item, Sink, Depth + 1);
        Sink.add(']');
    }
    /* The content is followed by a NUL character, this is the fastest way to provide it */
    static bool parse(rapidjson::Document& Document, const content& Content, bool In_Place)
    {
        return !(In_Place ? Document.ParseInsitu(Content.Data) : Document.Parse(Content.Data)).HasParseError();
    }
    template<bool In_Place>
    static bool read(const content& Content, sink& Sink)
    {
        rapidjson::Document Document;
        if (!parse(Document, Content, In_Place))
            return false;
        item(Document, Sink, 0);
        return true;
    }
    template<bool In_Place>
    static bool find(const content& Content, sink& Sink)
    {
        rapidjson::Document Document;
        if (!parse(Document, Content, In_Place) || !Document.IsObject())
            return false;
        const rapidjson::Value& Value = Document["info"]["title"];
        Sink.add('S', std::string_view(Value.GetString(), Value.GetStringLength()));
        return true;
    }
}
#endif
#if WITH(4)
namespace lib4 { static const library Library = { "RapidJSON, DOM (tree)", rapidjson_common::read<false>, rapidjson_common::find<false> }; }
#endif
#if WITH(5)
namespace lib5 { static const library Library = { "RapidJSON, DOM (tree), in place", rapidjson_common::read<true>, rapidjson_common::find<true> }; }
#endif
#if WITH(6) || WITH(7)
namespace rapidjson_sax_common
{
    typedef rapidjson::SizeType size;
    struct handler
    {
        sink& Sink;
        bool Null() { Sink.add('n'); return true; }
        bool Bool(bool Value) { Sink.boolean(Value); return true; }
        bool Int(int Value) { Sink.number(Value); return true; }
        bool Uint(unsigned Value) { Sink.number(Value); return true; }
        bool Int64(int64_t Value) { Sink.number((double)Value); return true; }
        bool Uint64(uint64_t Value) { Sink.number((double)Value); return true; }
        bool Double(double Value) { Sink.number(Value); return true; }
        bool RawNumber(const char*, size, bool) { return true; }
        bool String(const char* Value, size Size, bool) { Sink.add('S', std::string_view(Value, Size)); return true; }
        bool Key(const char* Value, size Size, bool) { Sink.add('K', std::string_view(Value, Size)); return true; }
        bool StartObject() { Sink.add('{'); return true; }
        bool EndObject(size) { Sink.add('}'); return true; }
        bool StartArray() { Sink.add('['); return true; }
        bool EndArray(size) { Sink.add(']'); return true; }
    };
    struct find_handler : rapidjson::BaseReaderHandler<rapidjson::UTF8<>, find_handler>
    {
        sink& Sink;
        int   Depth = 0;
        bool  Is_Info = false, Is_Title = false, Found = false;
        explicit find_handler(sink& Sink_) : Sink(Sink_) {}
        bool Default() { Is_Title = false; return true; }
        bool String(const char* Value, size Size, bool)
        {
            if (!Is_Title)
                return true;
            Sink.add('S', std::string_view(Value, Size));
            Found = true;
            return false; /* Stop */
        }
        bool Key(const char* Value, size Size, bool)
        {
            const std::string_view Name(Value, Size);
            if (Depth == 1)
                Is_Info = Name == "info";
            Is_Title = Depth == 2 && Is_Info && Name == "title";
            return true;
        }
        bool StartObject() { Depth++; return Default(); }
        bool EndObject(size) { Depth--; return Default(); }
        bool StartArray() { Depth++; return Default(); }
        bool EndArray(size) { Depth--; return Default(); }
    };
    template<bool In_Place, typename Handler>
    static bool parse(const content& Content, Handler& Handler_)
    {
        rapidjson::Reader Reader;
        if (In_Place)
        {
            rapidjson::InsituStringStream Stream(Content.Data);
            return !Reader.Parse<rapidjson::kParseInsituFlag>(Stream, Handler_).IsError();
        }
        rapidjson::StringStream Stream(Content.Data);
        return !Reader.Parse(Stream, Handler_).IsError();
    }
    template<bool In_Place>
    static bool read(const content& Content, sink& Sink) { handler Handler { Sink }; return parse<In_Place>(Content, Handler); }
    template<bool In_Place>
    static bool find(const content& Content, sink& Sink) { find_handler Handler(Sink); parse<In_Place>(Content, Handler); return Handler.Found; }
}
#endif
#if WITH(6)
namespace lib6 { static const library Library = { "RapidJSON, SAX (events)", rapidjson_sax_common::read<false>, rapidjson_sax_common::find<false> }; }
#endif
#if WITH(7)
namespace lib7 { static const library Library = { "RapidJSON, SAX (events), in place", rapidjson_sax_common::read<true>, rapidjson_sax_common::find<true> }; }
#endif

#if WITH(8)
#include "nlohmann/single_include/nlohmann/json.hpp"
namespace lib8
{
    typedef nlohmann::ordered_json json; /* The other libraries also keep the order of the members */
    static void level(const json& Parent, sink& Sink, int Depth);
    static INLINE void item(const json& Value, sink& Sink, int Depth)
    {
        switch (Value.type())
        {
            case json::value_t::object:
            case json::value_t::array: level(Value, Sink, Depth); break;
            case json::value_t::string: Sink.add('S', Value.get_ref<const std::string&>()); break;
            case json::value_t::boolean: Sink.boolean(Value.get<bool>()); break;
            case json::value_t::null: Sink.add('n'); break;
            default: Sink.number(Value.get<double>());
        }
    }
    static void level(const json& Parent, sink& Sink, int Depth)
    {
        if (Parent.is_object())
        {
            Sink.add('{');
            if (Depth < Depth_Max)
                for (const auto& Member : Parent.items())
                {
                    Sink.add('K', Member.key());
                    item(Member.value(), Sink, Depth + 1);
                }
            Sink.add('}');
            return;
        }
        Sink.add('[');
        if (Depth < Depth_Max)
            for (const auto& Item : Parent)
                item(Item, Sink, Depth + 1);
        Sink.add(']');
    }
    static bool read(const content& Content, sink& Sink)
    {
        const json Root = json::parse(Content.Data, Content.Data + Content.Size, nullptr, false);
        if (Root.is_discarded())
            return false;
        item(Root, Sink, 0);
        return true;
    }
    static bool find(const content& Content, sink& Sink)
    {
        const json Root = json::parse(Content.Data, Content.Data + Content.Size, nullptr, false);
        if (Root.is_discarded())
            return false;
        Sink.add('S', Root["info"]["title"].get_ref<const std::string&>());
        return true;
    }
    static const library Library = { "nlohmann/json", read, find };
}
#endif

#if WITH(9) || WITH(10)
#include "yyjson/src/yyjson.h"
namespace yyjson_common
{
    static void level(yyjson_val* Parent, sink& Sink, int Depth);
    static INLINE void item(yyjson_val* Value, sink& Sink, int Depth)
    {
        switch (yyjson_get_type(Value))
        {
            case YYJSON_TYPE_STR: Sink.add('S', std::string_view(yyjson_get_str(Value), yyjson_get_len(Value))); break;
            case YYJSON_TYPE_NUM: Sink.number(yyjson_get_num(Value)); break;
            case YYJSON_TYPE_BOOL: Sink.boolean(yyjson_get_bool(Value)); break;
            case YYJSON_TYPE_NULL: Sink.add('n'); break;
            default: level(Value, Sink, Depth);
        }
    }
    static void level(yyjson_val* Parent, sink& Sink, int Depth)
    {
        if (yyjson_is_obj(Parent))
        {
            Sink.add('{');
            yyjson_obj_iter Iter = yyjson_obj_iter_with(Parent);
            if (Depth < Depth_Max)
                while (yyjson_val* const Key = yyjson_obj_iter_next(&Iter))
                {
                    Sink.add('K', std::string_view(yyjson_get_str(Key), yyjson_get_len(Key)));
                    item(yyjson_obj_iter_get_val(Key), Sink, Depth + 1);
                }
            Sink.add('}');
            return;
        }
        Sink.add('[');
        yyjson_arr_iter Iter = yyjson_arr_iter_with(Parent);
        if (Depth < Depth_Max)
            while (yyjson_val* const Item = yyjson_arr_iter_next(&Iter))
                item(Item, Sink, Depth + 1);
        Sink.add(']');
    }
    template<bool In_Place>
    static bool read(const content& Content, sink& Sink)
    {
        yyjson_doc* const Document = yyjson_read_opts(Content.Data, Content.Size, In_Place ? YYJSON_READ_INSITU : 0, NULL, NULL);
        if (!Document)
            return false;
        item(yyjson_doc_get_root(Document), Sink, 0);
        yyjson_doc_free(Document);
        return true;
    }
    template<bool In_Place>
    static bool find(const content& Content, sink& Sink)
    {
        yyjson_doc* const Document = yyjson_read_opts(Content.Data, Content.Size, In_Place ? YYJSON_READ_INSITU : 0, NULL, NULL);
        yyjson_val* const Value = yyjson_obj_get(yyjson_obj_get(yyjson_doc_get_root(Document), "info"), "title");
        if (Value)
            Sink.add('S', std::string_view(yyjson_get_str(Value), yyjson_get_len(Value)));
        yyjson_doc_free(Document);
        return Value != NULL;
    }
}
#endif
#if WITH(9)
namespace lib9 { static const library Library = { "yyjson", yyjson_common::read<false>, yyjson_common::find<false> }; }
#endif
#if WITH(10)
namespace lib10 { static const library Library = { "yyjson, in place", yyjson_common::read<true>, yyjson_common::find<true> }; }
#endif

#if WITH(11) || WITH(12)
/* simdjson, and the layer with the same interface over tfsjson */
template<typename Api>
struct simdjson_api
{
    typedef typename Api::json_type type;
    typedef typename Api::value value;
    static bool level(value Parent, type Type, sink& Sink, int Depth)
    {
        if (Type == type::object)
        {
            typename Api::object Object;
            if (Parent.get_object().get(Object))
                return false;
            Sink.add('{');
            if (Depth < Depth_Max)
                for (auto Result : Object)
                {
                    typename Api::field Field;
                    std::string_view Name;
                    if (std::move(Result).get(Field) || Field.unescaped_key().get(Name))
                        return false;
                    Sink.add('K', Name);
                    if (!item(Field.value(), Sink, Depth + 1))
                        return false;
                }
            Sink.add('}');
            return true;
        }
        typename Api::array Array;
        if (Parent.get_array().get(Array))
            return false;
        Sink.add('[');
        if (Depth < Depth_Max)
            for (auto Result : Array)
            {
                value Item;
                if (std::move(Result).get(Item) || !item(Item, Sink, Depth + 1))
                    return false;
            }
        Sink.add(']');
        return true;
    }
    static INLINE bool item(value Value, sink& Sink, int Depth)
    {
        type Type;
        if (Value.type().get(Type))
            return false;
        switch (Type)
        {
            case type::string:
            {
                std::string_view String;
                if (Value.get_string().get(String))
                    return false;
                Sink.add('S', String);
                return true;
            }
            case type::number:
            {
                double Number;
                if (Value.get_double().get(Number))
                    return false;
                Sink.number(Number);
                return true;
            }
            case type::boolean:
            {
                bool Boolean;
                if (Value.get_bool().get(Boolean))
                    return false;
                Sink.boolean(Boolean);
                return true;
            }
            case type::object:
            case type::array:
                return level(Value, Type, Sink, Depth);
            default:
            {
                bool Is_Null;
                if (Value.is_null().get(Is_Null) || !Is_Null)
                    return false;
                Sink.add('n');
                return true;
            }
        }
    }
    static typename Api::parser& parser() /* Kept between the documents, as recommended */
    {
        static typename Api::parser Parser;
        return Parser;
    }
    static bool read(const content& Content, sink& Sink)
    {
        typename Api::document Document;
        value Root;
        return !parser().iterate(Content.Data, Content.Size, Content.Size + 64).get(Document)
            && !Document.get_value().get(Root) && item(Root, Sink, 0) && Document.at_end();
    }
    static bool find(const content& Content, sink& Sink)
    {
        typename Api::document Document;
        std::string_view Value;
        if (parser().iterate(Content.Data, Content.Size, Content.Size + 64).get(Document)
         || Document["info"]["title"].get_string().get(Value))
            return false;
        Sink.add('S', Value);
        return true;
    }
};
#endif

#if WITH(11)
#include "simdjson/singleheader/simdjson.h"
namespace lib11
{
    struct names
    {
        typedef simdjson::ondemand::parser parser;
        typedef simdjson::ondemand::document document;
        typedef simdjson::ondemand::value value;
        typedef simdjson::ondemand::object object;
        typedef simdjson::ondemand::array array;
        typedef simdjson::ondemand::field field;
        typedef simdjson::ondemand::json_type json_type;
    };
    static const library Library = { "simdjson, On-Demand", simdjson_api<names>::read, simdjson_api<names>::find };
}
#endif

#if WITH(12)
#define TFSJSON_SIMDJSON_NAMESPACE tfsjson_simdjson /* Both have the same namespace */
#include "tfsjson/tfsjson_simdjson.h"
namespace lib12
{
    struct names
    {
        typedef tfsjson_simdjson::ondemand::parser parser;
        typedef tfsjson_simdjson::ondemand::document document;
        typedef tfsjson_simdjson::ondemand::value value;
        typedef tfsjson_simdjson::ondemand::object object;
        typedef tfsjson_simdjson::ondemand::array array;
        typedef tfsjson_simdjson::ondemand::field field;
        typedef tfsjson_simdjson::ondemand::json_type json_type;
    };
    static const library Library = { "**tfsjson, simdjson layer**", simdjson_api<names>::read, simdjson_api<names>::find };
}
#endif

static const char* const Behaviors[][2] =
{
    { "Truncated",                 "{\"a\":[1,2" },
    { "Comma at the end",          "{\"a\":[1,2,],\"b\":3,}" },
    { "Missing comma",             "{\"a\":[1 2],\"b\":3}" },
    { "Wrong closing bracket",     "{\"a\":[1},\"b\":2}" },
    { "Missing value",             "{\"a\":,\"b\":2}" },
    { "Comment",                   "{\"a\":1, /* x */ \"b\":2}" },
    { "Single quotes",             "{'a':1,\"b\":2}" },
    { "NaN",                       "{\"a\":NaN,\"b\":2}" },
    { "Number with a leading 0",   "{\"a\":01,\"b\":2}" },
    { "Same name twice",           "{\"a\":1,\"a\":2}" },
    { "Unknown escape sequence",   "{\"a\":\"x\\qy\",\"b\":2}" },
    { "Lone surrogate",            "{\"a\":\"\\ud800\",\"b\":2}" },
    { "Line feed in a string",     "{\"a\":\"x\ny\",\"b\":2}" },
    { "Invalid UTF-8",             "{\"a\":\"\xFF\",\"b\":2}" },
    { "BOM",                       "\xEF\xBB\xBF{\"a\":1}" },
    { "Text after the end",        "{\"a\":1}x" },
    { "2 values",                  "{\"a\":1}\n{\"a\":2}" },
    { "Integer of 20 digits",      "{\"a\":12345678901234567890}" },
    { "Empty",                     "" },
};
static const char* const Deep[] = { "[", "]" };

static const library* const Libraries[] =
{
#if WITH(0)
    &lib0::Library,
#endif
#if WITH(1)
    &lib1::Library,
#endif
#if WITH(2)
    &lib2::Library,
#endif
#if WITH(3)
    &lib3::Library,
#endif
#if WITH(4)
    &lib4::Library,
#endif
#if WITH(5)
    &lib5::Library,
#endif
#if WITH(6)
    &lib6::Library,
#endif
#if WITH(7)
    &lib7::Library,
#endif
#if WITH(8)
    &lib8::Library,
#endif
#if WITH(9)
    &lib9::Library,
#endif
#if WITH(10)
    &lib10::Library,
#endif
#if WITH(11)
    &lib11::Library,
#endif
#if WITH(12)
    &lib12::Library,
#endif
    NULL
};

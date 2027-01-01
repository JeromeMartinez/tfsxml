/* Same interface for each compared XML parser. Text is provided only for the elements without sub-elements */
#pragma once
#include "common.h"

/* Content for the benchmark, and what must be read from it */
static std::string generate(generator& Generator, size_t Size, sink& Read, sink& Find)
{
    std::string Out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<library>\n  <books>\n";
    Out.reserve(Size + 2000); /* Not twice the size in memory */
    const auto random = [&](unsigned Max) { return Generator.random(Max); };
    const auto text = [&](unsigned Count) { return Generator.words(Count, 30, " & ", " < "); };
    const auto element = [&](const char* Indent, const char* Name, const std::string& Text) {
        Read.add('<', Name);
        Read.add('T', Text);
        Read.add('>');
        Out += std::string(Indent) + '<' + Name + '>';
        for (char c : Text)
            c == '&' ? Out += "&amp;" : c == '<' ? Out += "&lt;" : Out += c;
        Out += std::string("</") + Name + ">\n";
    };
    Read.add('<', "library");
    Read.add('<', "books");
    unsigned Id = 0;
    do
    {
        const std::string Id_Text = std::to_string(++Id);
        Out += "    <book id=\"" + Id_Text + "\" lang=\"en\" available=\"true\">\n";
        Read.add('<', "book");
        Read.add('A', "id"); Read.add('V', Id_Text);
        Read.add('A', "lang"); Read.add('V', "en");
        Read.add('A', "available"); Read.add('V', "true");
        element("      ", "title", text(2 + random(5)));
        element("      ", "author", text(2));
        element("      ", "year", std::to_string(1900 + random(125)));
        element("      ", "price", std::to_string(random(100)) + ".5");
        Out += "      <tags>\n";
        Read.add('<', "tags");
        for (unsigned i = random(4) + 1; i; i--)
            element("        ", "tag", text(1));
        Out += "      </tags>\n";
        Read.add('>');
        element("      ", "summary", text(10 + random(40)));
        Out += "    </book>\n";
        Read.add('>');
    }
    while (Out.size() + 100 < Size);
    Out += "  </books>\n  <info>\n";
    Read.add('>');
    Read.add('<', "info");
    element("    ", "count", std::to_string(Id));
    element("    ", "title", "Books & more");
    Find.add('T', "Books & more");
    Out += "  </info>\n</library>\n";
    Read.add('>');
    Read.add('>');
    return Out;
}

static std::string generate_other(generator& Generator, int Kind, size_t Size, sink& Read)
{
    std::string Out = "<list>\n";
    const auto attribute = [&](const char* Name, const std::string& Value) {
        Read.add('A', Name);
        Read.add('V', Value);
        Out += std::string(" ") + Name + "=\"" + Value + '"';
    };
    const auto element = [&](const char* Name, const std::string& Text) {
        Read.add('<', Name);
        Read.add('T', Text);
        Read.add('>');
        Out += std::string("<") + Name + '>';
        for (char c : Text)
            c == '&' ? Out += "&amp;" : c == '<' ? Out += "&lt;" : Out += c;
        Out += std::string("</") + Name + '>';
    };
    Read.add('<', "list");
    for (unsigned Id = 1; Out.size() < Size; Id++)
    {
        switch (Kind)
        {
            case content_values:
                Read.add('<', "point");
                Out += "  <point";
                attribute("id", std::to_string(Id));
                attribute("name", Generator.words(1, 1, "", ""));
                attribute("x", std::to_string(Generator.random(1000)) + ".25");
                attribute("y", std::to_string(Generator.random(1000)));
                attribute("visible", Generator.random(2) ? "true" : "false");
                Read.add('>');
                Out += "/>";
                break;
            case content_long:
                element("p", Generator.words(50 + Generator.random(200), 100, " & ", " < "));
                break;
            default:
                Read.add('<', "row");
                Out += "<row>";
                element("a", std::to_string(Id));
                element("b", std::to_string(Generator.random(100)));
                element("c", Generator.words(1, 1, "", ""));
                Read.add('>');
                Out += "</row>";
        }
        Out += '\n';
    }
    Read.add('>');
    return Out + "</list>\n";
}

#if WITH(0)
#include "tfsxml/tfsxml.h"
namespace lib0
{
    static buffer Buffer;
    /* Not inline, so the usual case is without function call, as with the other libraries */
    static NOINLINE void add_encoded(sink& Sink, char Type, const tfsxml_string& Value)
    {
        char* const Data = Buffer.reserve((size_t)Value.len + 64);
        Sink.add(Type, std::string_view(Data, (size_t)tfsxml_decode_buffer(Data, Value.len + 64, &Value)));
    }
    static void add(sink& Sink, char Type, const tfsxml_string& Value)
    {
        if (Value.flags & TFSXML_ENCODED)
            add_encoded(Sink, Type, Value);
        else
            Sink.add(Type, std::string_view(Value.buf, (size_t)Value.len));
    }
    /* Any content: each element is entered, its text is used if it has no sub-element */
    static int level(tfsxml_parser& P, sink& Sink, int Depth)
    {
        tfsxml_string Name, Value, Text = { NULL, 0, 0 };
        int Result;
        bool Has_Elements = false;
        for (;;)
        {
            if (!Has_Elements) /* Else the text is not used, so it is not requested */
            {
                if ((Result = tfsxml_text(&P, &Value)) == TFSXML_MORE)
                    break;
                if (Result == TFSXML_OK)
                    Text = Value;
            }
            if ((Result = tfsxml_next(&P, &Name)) != TFSXML_OK)
                break;
            if (tfsxml_type(&Name) != TFSXML_ELEMENT)
                continue;
            Has_Elements = true;
            Sink.add('<', std::string_view(Name.buf, (size_t)Name.len));
            while ((Result = tfsxml_attr(&P, &Name, &Value)) == TFSXML_OK)
            {
                Sink.add('A', std::string_view(Name.buf, (size_t)Name.len));
                add(Sink, 'V', Value);
            }
            if (Depth < Depth_Max && (Result == TFSXML_MORE || (Result = tfsxml_enter(&P)) == TFSXML_MORE || (Result == TFSXML_OK && level(P, Sink, Depth + 1) == TFSXML_MORE)))
                return TFSXML_MORE;
            Sink.add('>');
        }
        if (Depth && !Has_Elements && Text.len)
            add(Sink, 'T', Text);
        return Result;
    }
    static bool read(const content& Content, sink& Sink)
    {
        tfsxml_parser P;
        if (tfsxml_init(&P, Content.Data, Content.Size, 0))
            return false;
        tfsxml_finish(&P);
        return level(P, Sink, 0) != TFSXML_MORE;
    }
    static bool find(const content& Content, sink& Sink)
    {
        static const char* const Path[] = { "library", "info", "title" };
        tfsxml_parser P;
        tfsxml_string Name, Value;
        if (tfsxml_init(&P, Content.Data, Content.Size, 0))
            return false;
        tfsxml_finish(&P);
        for (int i = 0; !tfsxml_next(&P, &Name);)
        {
            if (!tfsxml_equal(Name, Path[i]))
                continue;
            if (i == 2)
            {
                if (tfsxml_value(&P, &Value))
                    return false;
                add(Sink, 'T', Value);
                return true;
            }
            if (tfsxml_enter(&P))
                return false;
            i++;
        }
        return false;
    }
    static const library Library = { "**tfsxml, C**", read, find };
}
#endif

#if WITH(1)
#include "tfsxml/tfsxml.h"
namespace lib1
{
    /* The interface provides either the value or the sub-elements, so the names of the elements with sub-elements must be known */
    static bool is_container(const tfsxml::string& Name) { return Name == "book" || Name == "tags" || Name == "books" || Name == "library" || Name == "info"
        || Name == "list" || Name == "row"; }
    static void level(const tfsxml::element& Element, sink& Sink, tfsxml::buffer& Decoded, int Depth)
    {
        if (Element.type() != TFSXML_ELEMENT)
            return;
        Sink.add('<', Element.name().raw());
        for (const auto& Attribute : Element.attributes())
        {
            Sink.add('A', Attribute.name.raw());
            Sink.add('V', Attribute.value.view(Decoded));
        }
        if (is_container(Element.name()))
        {
            if (Depth < Depth_Max)
                for (const auto& Child : Element)
                    level(Child, Sink, Decoded, Depth + 1);
        }
        else if (const tfsxml::string Value = Element.value())
            Sink.add('T', Value.view(Decoded));
        Sink.add('>');
    }
    static bool read(const content& Content, sink& Sink)
    {
        tfsxml::document Document(Content.Data, Content.Size);
        tfsxml::buffer Decoded;
        for (const auto& Element : Document)
            level(Element, Sink, Decoded, 0);
        return Document.is_complete();
    }
    static bool find(const content& Content, sink& Sink)
    {
        tfsxml::document Document(Content.Data, Content.Size);
        tfsxml::buffer Decoded;
        for (const auto& Library : Document)
            if (Library.name() == "library")
                for (const auto& Info : Library)
                    if (Info.name() == "info")
                        for (const auto& Field : Info)
                            if (Field.name() == "title")
                            {
                                Sink.add('T', Field.value().view(Decoded));
                                return true;
                            }
        return false;
    }
    static const library Library = { "**tfsxml, C++**", read, find };
}
#endif

/* tinyxml2, and the layer with the same interface over tfsxml */
template<typename Document, typename Element>
struct tinyxml2_api
{
    static void level(const Element* E, sink& Sink, int Depth)
    {
        Sink.add('<', E->Name());
        for (auto* A = E->FirstAttribute(); A; A = A->Next())
        {
            Sink.add('A', A->Name());
            Sink.add('V', A->Value());
        }
        const Element* Child = E->FirstChildElement();
        if (!Child)
        {
            const char* const Text = E->GetText();
            if (Text && *Text)
                Sink.add('T', Text);
        }
        if (Depth < Depth_Max)
            for (; Child; Child = Child->NextSiblingElement())
                level(Child, Sink, Depth + 1);
        Sink.add('>');
    }
    static bool read(const content& Content, sink& Sink)
    {
        Document D;
        D.Parse(Content.Data, Content.Size);
        for (const Element* E = D.FirstChildElement(); E; E = E->NextSiblingElement())
            level(E, Sink, 0);
        return !D.Error();
    }
    static bool find(const content& Content, sink& Sink)
    {
        Document D;
        D.Parse(Content.Data, Content.Size);
        const Element* E = D.FirstChildElement("library");
        if (E)
            E = E->FirstChildElement("info");
        if (E)
            E = E->FirstChildElement("title");
        if (!E || !E->GetText())
            return false;
        Sink.add('T', E->GetText());
        return true;
    }
};

#if WITH(2)
#define tinyxml2 tfsxml_tinyxml2 /* Both have the same namespace */
#include "tfsxml/tfsxml_tinyxml2.h"
#undef tinyxml2
#undef TINYXML2_MAJOR_VERSION
#undef TINYXML2_MINOR_VERSION
#undef TINYXML2_PATCH_VERSION
namespace lib2
{
    typedef tinyxml2_api<tfsxml_tinyxml2::XMLDocument, tfsxml_tinyxml2::XMLElement> api;
    static const library Library = { "**tfsxml, tinyxml2 layer**", api::read, api::find };
}
#endif

#if WITH(3)
#include "tinyxml2/tinyxml2.h"
namespace lib3
{
    typedef tinyxml2_api<tinyxml2::XMLDocument, tinyxml2::XMLElement> api;
    static const library Library = { "tinyxml2", api::read, api::find };
}
#endif

#if WITH(4) || WITH(5)
#include "pugixml/src/pugixml.hpp"
namespace pugixml_common
{
    static void level(const pugi::xml_node& Node, sink& Sink, int Depth)
    {
        Sink.add('<', Node.name());
        for (const pugi::xml_attribute& Attribute : Node.attributes())
        {
            Sink.add('A', Attribute.name());
            Sink.add('V', Attribute.value());
        }
        bool Has_Elements = false;
        for (const pugi::xml_node& Child : Node)
            if (Child.type() == pugi::node_element)
            {
                Has_Elements = true;
                if (Depth < Depth_Max)
                    level(Child, Sink, Depth + 1);
            }
        if (!Has_Elements)
        {
            const char* const Text = Node.child_value();
            if (*Text)
                Sink.add('T', Text);
        }
        Sink.add('>');
    }
    static bool load(pugi::xml_document& Document, const content& Content, bool In_Place)
    {
        return In_Place ? Document.load_buffer_inplace(Content.Data, Content.Size) : Document.load_buffer(Content.Data, Content.Size);
    }
    template<bool In_Place>
    static bool read(const content& Content, sink& Sink)
    {
        pugi::xml_document Document;
        const bool Result = load(Document, Content, In_Place);
        for (const pugi::xml_node& Child : Document)
            if (Child.type() == pugi::node_element)
                level(Child, Sink, 0);
        return Result;
    }
    template<bool In_Place>
    static bool find(const content& Content, sink& Sink)
    {
        pugi::xml_document Document;
        load(Document, Content, In_Place);
        const pugi::xml_node Node = Document.child("library").child("info").child("title");
        if (!Node)
            return false;
        Sink.add('T', Node.child_value());
        return true;
    }
}
#endif
#if WITH(4)
namespace lib4 { static const library Library = { "pugixml", pugixml_common::read<false>, pugixml_common::find<false> }; }
#endif
#if WITH(5)
namespace lib5 { static const library Library = { "pugixml, in place", pugixml_common::read<true>, pugixml_common::find<true> }; }
#endif

#if WITH(6)
#include "expat/expat/lib/expat.h"
namespace lib6
{
    /* Text is provided in several parts */
    struct state
    {
        sink&       Sink;
        XML_Parser  Parser;
        std::string Text;
        bool        Is_Leaf = false;
        int         Depth = 0, Match = 0;
        bool        Found = false;
    };
    static void XMLCALL start(void* Data, const XML_Char* Name, const XML_Char** Attributes)
    {
        state& S = *(state*)Data;
        S.Sink.add('<', Name);
        for (; *Attributes; Attributes += 2)
        {
            S.Sink.add('A', Attributes[0]);
            S.Sink.add('V', Attributes[1]);
        }
        S.Text.clear();
        S.Is_Leaf = true;
    }
    static void XMLCALL end(void* Data, const XML_Char*)
    {
        state& S = *(state*)Data;
        if (S.Is_Leaf && !S.Text.empty())
            S.Sink.add('T', S.Text);
        S.Is_Leaf = false;
        S.Sink.add('>');
    }
    static void XMLCALL text(void* Data, const XML_Char* Text, int Size)
    {
        state& S = *(state*)Data;
        if (S.Is_Leaf)
            S.Text.append(Text, (size_t)Size);
    }
    static bool read(const content& Content, sink& Sink)
    {
        const XML_Parser Parser = XML_ParserCreate(NULL);
        state S { Sink, Parser, std::string() };
        XML_SetUserData(Parser, &S);
        XML_SetElementHandler(Parser, start, end);
        XML_SetCharacterDataHandler(Parser, text);
        const bool Result = XML_Parse(Parser, Content.Data, (int)Content.Size, XML_TRUE) == XML_STATUS_OK;
        XML_ParserFree(Parser);
        return Result;
    }

    static void XMLCALL find_start(void* Data, const XML_Char* Name, const XML_Char**)
    {
        static const char* const Path[] = { "library", "info", "title" };
        state& S = *(state*)Data;
        if (S.Match == S.Depth && S.Match < 3 && !strcmp(Name, Path[S.Match]))
            S.Is_Leaf = ++S.Match == 3;
        S.Depth++;
    }
    static void XMLCALL find_end(void* Data, const XML_Char*)
    {
        state& S = *(state*)Data;
        if (S.Is_Leaf)
        {
            S.Sink.add('T', S.Text);
            S.Is_Leaf = false;
            S.Found = true;
            XML_StopParser(S.Parser, XML_FALSE);
        }
        S.Depth--;
        if (S.Match > S.Depth)
            S.Match = S.Depth;
    }
    static bool find(const content& Content, sink& Sink)
    {
        const XML_Parser Parser = XML_ParserCreate(NULL);
        state S { Sink, Parser, std::string() };
        XML_SetUserData(Parser, &S);
        XML_SetElementHandler(Parser, find_start, find_end);
        XML_SetCharacterDataHandler(Parser, text);
        XML_Parse(Parser, Content.Data, (int)Content.Size, XML_TRUE);
        XML_ParserFree(Parser);
        return S.Found;
    }
    static const library Library = { "expat", read, find };
}
#endif

#if WITH(7)
#include <libxml/parser.h>
#include <libxml/tree.h>
namespace lib7
{
    static const char* str(const xmlChar* Value) { return Value ? (const char*)Value : ""; }
    /* Without copy in the usual case of a single text */
    static void add(sink& Sink, char Type, const xmlNode* Node, bool Even_If_Empty)
    {
        if (!Node || (!Node->next && Node->type == XML_TEXT_NODE))
        {
            const char* const Text = Node ? str(Node->content) : "";
            if (*Text || Even_If_Empty)
                Sink.add(Type, Text);
            return;
        }
        std::string Text;
        for (; Node; Node = Node->next)
            if (Node->type == XML_TEXT_NODE || Node->type == XML_CDATA_SECTION_NODE)
                Text += str(Node->content);
        Sink.add(Type, Text);
    }
    static void level(const xmlNode* Node, sink& Sink, int Depth)
    {
        Sink.add('<', str(Node->name));
        for (const xmlAttr* Attribute = Node->properties; Attribute; Attribute = Attribute->next)
        {
            Sink.add('A', str(Attribute->name));
            add(Sink, 'V', Attribute->children, true);
        }
        bool Has_Elements = false;
        for (const xmlNode* Child = Node->children; Child; Child = Child->next)
            if (Child->type == XML_ELEMENT_NODE)
            {
                Has_Elements = true;
                if (Depth < Depth_Max)
                    level(Child, Sink, Depth + 1);
            }
        if (!Has_Elements)
            add(Sink, 'T', Node->children, false);
        Sink.add('>');
    }
    static const int Options = XML_PARSE_NOENT | XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING;
    static bool read(const content& Content, sink& Sink)
    {
        const xmlDocPtr Document = xmlReadMemory(Content.Data, (int)Content.Size, NULL, NULL, Content.Size < 100000000 ? Options : Options | XML_PARSE_HUGE);
        if (!Document)
            return false;
        if (const xmlNode* const Root = xmlDocGetRootElement(Document))
            level(Root, Sink, 0);
        xmlFreeDoc(Document);
        return true;
    }
    static const xmlNode* child(const xmlNode* Node, const char* Name)
    {
        for (Node = Node ? Node->children : NULL; Node; Node = Node->next)
            if (Node->type == XML_ELEMENT_NODE && !strcmp(str(Node->name), Name))
                break;
        return Node;
    }
    static bool find(const content& Content, sink& Sink)
    {
        const xmlDocPtr Document = xmlReadMemory(Content.Data, (int)Content.Size, NULL, NULL, Content.Size < 100000000 ? Options : Options | XML_PARSE_HUGE);
        if (!Document)
            return false;
        const xmlNode* const Node = child(child(xmlDocGetRootElement(Document), "info"), "title");
        if (Node)
            add(Sink, 'T', Node->children, true);
        xmlFreeDoc(Document);
        return Node != NULL;
    }
    static const library Library = { "libxml2", read, find };
}
#endif

static const char* const Behaviors[][2] =
{
    { "Truncated",                 "<a><b>1</b><c>2" },
    { "End tag not matching",      "<a><b>1</c><d>2</d></a>" },
    { "Lone &",                    "<a><b>x & y</b><d>2</d></a>" },
    { "Unknown entity",            "<a><b>&foo;</b><d>2</d></a>" },
    { "Entity in the DTD",         "<!DOCTYPE a [<!ENTITY foo \"bar\">]><a><b>&foo;</b></a>" },
    { "Attribute twice",           "<a><b x=\"1\" x=\"2\"/><d>2</d></a>" },
    { "Attribute without quote",   "<a><b x=1>y</b><d>2</d></a>" },
    { "Attribute without value",   "<a><b x>y</b><d>2</d></a>" },
    { "2 roots",                   "<a>1</a><b>2</b>" },
    { "Text after the root",       "<a>1</a>x" },
    { "Invalid UTF-8",             "<a><b>\xFF</b><d>2</d></a>" },
    { "CDATA and text",            "<a>x<![CDATA[<y>]]>z</a>" },
    { "Empty",                     "" },
    { "Not XML",                   "abc" },
};
static const char* const Deep[] = { "<a>", "</a>" };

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
    NULL
};

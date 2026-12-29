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
 * Trace of a content parsed with tinyxml2, with the format of the traces of
 * tfsxml ("mixed" walk of RegressionTest_Trace.c), for comparing tfsxml itself
 * (without the compatibility layer) with tinyxml2
 *
 * Not in the compared traces, not available with tinyxml2: count of consumed
 * bytes, encoded strings, ends of lists ("attr -1", "text -1"...).
 *
 * Differences by design, removed from both traces:
 * - whitespace only texts are not provided by tinyxml2 (also when they are
 *   beside a CDATA section)
 * - line endings are kept as is by tfsxml, and are LF with tinyxml2
 */

#ifndef REGRESSIONTEST_TINYXML2_TRACE_H
#define REGRESSIONTEST_TINYXML2_TRACE_H

#include "RegressionTest/RegressionTest.h"
#include "tfsxml/tfsxml.h"
#include "tinyxml2.h"
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace regressiontest_tinyxml2
{

/* Deepest level entered by the walks, same as in RegressionTest_Trace.c */
static const int trace_depth_max = 32;

inline void trace_line(std::string& out, int depth, const char* call)
{
    out.append((size_t)depth * 2, ' ');
    out += call;
}

/* Same escaping as in the traces */
inline void trace_string(std::string& out, const std::string& s)
{
    static const char hex[] = "0123456789ABCDEF";
    out += " \"";
    for (size_t i = 0; i < s.size(); i++) {
        const unsigned char c = (unsigned char)s[i];
        if (c == '\n') {
            out += "\\n";
        }
        else if (c == '\r') {
            out += "\\r";
        }
        else if (c == '"' || c == '\\') {
            out += '\\';
            out += (char)c;
        }
        else if (c == '\t') {
            out += "\\t";
        }
        else if (c < 0x20 || c >= 0x7F) {
            out += "\\x";
            out += hex[c >> 4];
            out += hex[c & 0xF];
        }
        else {
            out += (char)c;
        }
    }
    out += '"';
}

/** -------------------------------------------------------------------------
        tinyxml2
------------------------------------------------------------------------- **/

inline void trace_children(std::string& out, const tinyxml2::XMLNode* parent, int depth)
{
    std::string text;
    bool has_text = false;
    for (const tinyxml2::XMLNode* node = parent->FirstChild(); ; node = node->NextSibling()) {
        if (node && node->ToText()) {
            /* tfsxml provides consecutive texts and CDATA sections in one block */
            text += node->Value();
            has_text = true;
            continue;
        }
        if (has_text && !text.empty()) {
            trace_line(out, depth, "text 0");
            trace_string(out, text);
            out += '\n';
        }
        text.clear();
        has_text = false;
        if (!node) {
            break;
        }
        trace_line(out, depth, "next 0");
        const tinyxml2::XMLElement* e = node->ToElement();
        if (!e) {
            const std::string value = node->Value();
            trace_string(out, node->ToDeclaration() ? '?' + value + '?' : node->ToComment() ? "!--" + value + "--" : '!' + value);
            out += '\n';
            continue;
        }
        trace_string(out, e->Name());
        out += '\n';
        for (const tinyxml2::XMLAttribute* a = e->FirstAttribute(); a; a = a->Next()) {
            trace_line(out, depth, "attr 0");
            trace_string(out, a->Name());
            trace_string(out, a->Value());
            out += '\n';
        }
        if (depth < trace_depth_max && e->ClosingType() == tinyxml2::XMLElement::OPEN) {
            trace_line(out, depth, "enter 0\n");
            trace_children(out, e, depth + 1);
            trace_line(out, depth + 1, "next -1");
            trace_string(out, e->Name());
            out += '\n';
        }
    }
}

/* Return false if tinyxml2 rejects the content */
inline bool trace_from_tinyxml2(const std::string& data, std::string& out)
{
    tinyxml2::XMLDocument doc;
    if (doc.Parse(data.data(), data.size()) != tinyxml2::XML_SUCCESS) {
        return false;
    }
    trace_children(out, &doc, 0);
    return true;
}

/** -------------------------------------------------------------------------
        tfsxml
------------------------------------------------------------------------- **/

/* String of a trace, from its opening quote; pos is then after its closing quote */
inline std::string trace_unescape(const std::string& line, size_t& pos)
{
    std::string s;
    for (pos++; pos < line.size() && line[pos] != '"'; pos++) {
        if (line[pos] != '\\') {
            s += line[pos];
            continue;
        }
        switch (line[++pos]) {
            case 'n': s += '\n'; break;
            case 'r': s += '\r'; break;
            case 't': s += '\t'; break;
            case 'x':
                s += (char)strtoul(line.substr(pos + 1, 2).c_str(), NULL, 16);
                pos += 2;
                break;
            default: s += line[pos];
        }
    }
    pos++;
    return s;
}

/* LF for all line endings, before decoding ("&#13;" is not a line ending) */
inline std::string trace_normalize(const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '\r' && s[i] != '\n') {
            out += s[i];
            continue;
        }
        if (i + 1 < s.size() && (s[i + 1] == '\r' || s[i + 1] == '\n') && s[i + 1] != s[i]) {
            i++;
        }
        out += '\n';
    }
    return out;
}

/* Remove the whitespace only blocks around the CDATA sections of an encoded text */
inline std::string trace_remove_whitespaces(const std::string& s)
{
    std::string out;
    size_t pos = 0;
    while (pos < s.size()) {
        const size_t cdata = s.find("<![CDATA[", pos);
        const std::string text = s.substr(pos, cdata == std::string::npos ? cdata : cdata - pos);
        if (text.find_first_not_of(" \t\r\n\v\f") != std::string::npos) {
            out += text;
        }
        if (cdata == std::string::npos) {
            break;
        }
        const size_t end = s.find("]]>", cdata);
        pos = end == std::string::npos ? s.size() : end + 3;
        out += s.substr(cdata, pos - cdata);
    }
    return out;
}

inline void trace_append_decoded(void* s, const char* buf, unsigned len)
{
    ((std::string*)s)->append(buf, len);
}

/* Decoded version of an encoded text */
inline std::string trace_decode_text(const std::string& s)
{
    const std::string xml = "<a>" + s + "</a>";
    std::string out;
    tfsxml_string p, v;
    if (!tfsxml_init(&p, xml.data(), (unsigned)xml.size(), 0) && !tfsxml_next(&p, &v) && !tfsxml_value(&p, &v)) {
        tfsxml_decode(&out, &v, trace_append_decoded);
    }
    return out;
}

/* Decoded version of an encoded attribute value */
inline std::string trace_decode_attribute(const std::string& s)
{
    const char quote = s.find('"') == std::string::npos ? '"' : '\'';
    const std::string xml = std::string("<a a=") + quote + s + quote + "/>";
    std::string out;
    tfsxml_string p, n, v;
    if (!tfsxml_init(&p, xml.data(), (unsigned)xml.size(), 0) && !tfsxml_next(&p, &n) && !tfsxml_attr(&p, &n, &v)) {
        tfsxml_decode(&out, &v, trace_append_decoded);
    }
    return out;
}

/* From the trace used by the regression tests, without what is not available with tinyxml2 */
inline std::string trace_from_tfsxml(const std::string& data)
{
    walk_config config;
    trace t;
    memset(&config, 0, sizeof(config));
    config.mode = walk_mixed;
    trace_init(&t);
    walk((const unsigned char*)data.data(), data.size(), &config, &t);
    const std::string all(t.buf, t.len);
    trace_free(&t);

    std::string out;
    for (size_t begin = 0, end; begin < all.size(); begin = end + 1) {
        end = all.find('\n', begin);
        const std::string line = all.substr(begin, end - begin);
        size_t pos = line.find_first_not_of(' ');
        const int depth = (int)pos / 2;
        const size_t call_end = line.find(' ', line.find(' ', pos) + 1);
        const std::string call = line.substr(pos, call_end - pos);
        std::vector<std::string> encoded, decoded;
        for (pos = call_end; pos != std::string::npos && pos < line.size() && line[pos + 1] == '"'; ) {
            encoded.push_back(trace_unescape(line, ++pos));
            decoded.push_back(encoded.back());
            if (!line.compare(pos, 5, " -> \"")) {
                decoded.back() = trace_unescape(line, pos += 4);
            }
        }
        if (call == "text 0") {
            if (trace_decode_text(encoded[0]) != decoded[0]) {
                out += "ERROR: decoded text is not the one of the trace\n";
            }
            decoded[0] = trace_decode_text(trace_normalize(trace_remove_whitespaces(encoded[0])));
            if (decoded[0].empty()) {
                continue;
            }
        }
        else if (call == "next 0") {
            decoded[0] = trace_normalize(encoded[0]); /* Names are not decoded by tinyxml2 */
        }
        else if (call == "attr 0") {
            if (trace_decode_attribute(encoded[1]) != decoded[1]) {
                out += "ERROR: decoded value is not the one of the trace\n";
            }
            decoded[0] = encoded[0];
            decoded[1] = trace_decode_attribute(trace_normalize(encoded[1]));
        }
        else if ( call != "enter 0" && (call != "next -1" || !depth)) {
            continue;
        }
        trace_line(out, depth, call.c_str());
        for (size_t i = 0; i < decoded.size(); i++) {
            trace_string(out, decoded[i]);
        }
        out += '\n';
    }
    return out;
}

} /* namespace */

#endif

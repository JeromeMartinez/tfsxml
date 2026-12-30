#!/usr/bin/env python3
"""Generated documents for the regression tests.

Usage: Generate.py xml|malformed|json DIR [COUNT [SEED]]
           write COUNT documents (default 2000) in DIR, always the same ones for a SEED (default 1)
       Generate.py check-json TOOL DIR...
           compare the traces of tfsjson (TOOL is the RegressionTest executable) with the
           Python json module for all JSON files of the directories

xml: well-formed XML, with all kinds of markup, references, whitespaces and line endings
malformed: same with some random changes and invalid references
json: valid JSON
The expected result of XML documents is the one of tinyxml2 (RegressionTest_TinyXml2_Reference --reference DIR).
"""

import json
import os
import random
import re
import subprocess
import sys


class XmlGenerator:
    MISC = ['', 'c', ' - ', '>', '<a>', '\u00e9', '<![CDATA[', ']]>', '?>', '\r\n', '&amp;', '->', 'a-', '!']
    CDATA = ['', 'c', '<a>', '</r>', ']', ']]', '&amp;', '\r\n', '>', ' ', '<![CDATA[', '-->', '\u00e9']
    REFERENCES = ['&lt;', '&gt;', '&amp;', '&quot;', '&apos;', '&#65;', '&#x41;', '&#xe9;', '&#x20AC;', '&#x1F600;', '&#10;', '&#13;', '&#32;']
    TEXT = ['t', '\u00e9', '\U0001F600', ' ', '\n', '\r', '\r\n', '\n\r', '>', '/', '/>', '?>', '-->', ']]', '=', '--', '!', '?', '\t', ';', '#', ']', '"', "'"]
    PARTS = ['&', '&#', '&#x', '&b;', '#', 'x', ';', '1', 'a', ' ', '\n', '\n', '\r', '&lt;', '&amp;', '&#10;', '&#13;', '&#233;']
    TOKENS = ['<', '>', '/', '=', '"', "'", '&', '&#', ';', '<!--', '-->', '<![CDATA[', ']]>', '<!', '<?', '?>', '<!DOCTYPE', ' ', 'a', '</', '/>', '\0', '\n',
              '</a>', '<a>', 'x', '-', '!', '?', '[', ']', '']

    def __init__(self, seed, malformed):
        self.random = random.Random(seed)
        self.malformed = malformed

    def one(self, *items):
        return self.random.choice(items)

    def spaces(self):
        return self.one('', '', '', ' ', '\n', '\r\n', '\t', '  ', '\r')

    def name(self):
        return self.one('a', 'b', 'r', 'x:y', '_z', 'a-b', 'a.1', '\u00e9', 'CDATA', 'xml')

    def text(self, quote=None):
        if self.malformed and self.random.random() < .1:
            return ''.join(self.random.choice(self.PARTS) for _ in range(self.random.randrange(16))) # Mix of references and line endings
        items = [c for c in self.TEXT if c != quote]
        return ''.join(self.random.choice(self.REFERENCES if self.random.random() < .15 else items) for _ in range(self.random.randrange(4)))

    def attributes(self):
        out = ''
        names = set()
        for _ in range(self.one(0, 0, 1, 2, 3)):
            name = self.name()
            if name in names:
                continue
            names.add(name)
            quote = self.one('"', "'")
            out += self.one(' ', ' ', '\n', '\t', '\r\n', '  ') + name + self.one('', '', ' ', '\n') + '=' + self.one('', '', ' ', '\t')
            out += quote + self.text(quote) + self.one('', '', *(['<!--', '<![CDATA[', ']]>', '<a>'] if self.malformed else [])) + quote
        return out

    def comment(self):
        return '<!--' + self.random.choice(self.MISC) + '-->'

    def element(self, depth):
        name = self.name()
        out = '<' + name + self.attributes() + self.spaces()
        if self.random.random() < .25:
            return out + '/>'
        out += '>'
        for _ in range(self.random.randrange(5) if depth < 5 else 0):
            kind = self.random.random()
            if kind < .4:
                out += self.element(depth + 1)
            elif kind < .7:
                out += self.text()
            elif kind < .85:
                out += '<![CDATA[' + self.random.choice(self.CDATA) + ']]>'
            else:
                out += self.comment()
        return out + '</' + name + self.spaces() + '>'

    def document(self):
        out = self.one('', '', '\ufeff') + self.one('', '<?xml version="1.0"?>', '<?xml version="1.0" encoding="UTF-8" standalone=\'yes\' ?>')
        if self.one(0, 1):
            out += self.spaces() + self.comment()
        if self.one(0, 0, 1):
            out += self.spaces() + self.one('<!DOCTYPE a>', '<!DOCTYPE a SYSTEM "a.dtd">', '<!DOCTYPE a SYSTEM "a>b">',
                                            '<!DOCTYPE a [<!ELEMENT a ANY><!-- ]> \' --><?p ]>?><!ENTITY b "]>">\n]>')
        out += self.spaces() + self.element(0) + self.spaces()
        if self.one(0, 0, 1):
            out += self.comment() + self.spaces()
        if self.malformed:
            for _ in range(self.one(1, 1, 2, 3)):
                begin = self.random.randrange(len(out) + 1)
                end = min(len(out), begin + self.one(0, 0, 1, 2, 5))
                out = out[:begin] + self.random.choice(self.TOKENS) + out[end:]
        return out.encode('utf-8')


class JsonGenerator:
    CHARS = ['a', '\u00e9', '\U0001F600', ' ', '\\n', '\\"', '\\\\', '\\/', '\\u0041', '\\u00e9', '\\ud83d\\ude00', '\\u0000',
             '{', '}', '[', ']', ',', ':', '\\t', 'some words, long enough']

    def __init__(self, seed):
        self.random = random.Random(seed)

    def string(self):
        return '"' + ''.join(self.random.choice(self.CHARS) for _ in range(self.random.randrange(6))) + '"'

    def spaces(self):
        return self.random.choice(['', '', '', ' ', '\n', '\r\n\t'])

    def join(self, items):
        return self.spaces() + (self.spaces() + ',' + self.spaces()).join(items) + self.spaces()

    def value(self, depth):
        kind = self.random.random()
        count = self.random.randrange(5)
        if depth < 9 and kind < .25:
            return '[' + self.join([self.value(depth + 1) for _ in range(count)]) + ']'
        if depth < 9 and kind < .5:
            return '{' + self.join([self.string() + self.spaces() + ':' + self.spaces() + self.value(depth + 1) for _ in range(count)]) + '}'
        return self.random.choice([self.string(), self.string(), '0', '-1.5e+3', '12', '1E5', 'true', 'false', 'null'])

    def document(self):
        # The end of a number is known only with the next byte
        return (self.spaces() + self.value(0) + self.spaces() + ' ').encode('utf-8')


def generate(kind, directory, count, seed):
    generator = JsonGenerator(seed) if kind == 'json' else XmlGenerator(seed, kind == 'malformed')
    os.makedirs(directory, exist_ok=True)
    for i in range(count):
        with open(os.path.join(directory, '%05d.%s' % (i, 'json' if kind == 'json' else 'xml')), 'wb') as f:
            f.write(generator.document())


class Number(str):
    """Number as in the file"""


class Object(list):
    """Members of an object, including the ones with the same name"""


def expected_events(value, name, out):
    """Events from the Python objects: next (type and name), value (type and content), end"""
    if isinstance(value, Object):
        kind = 'object'
    elif isinstance(value, list):
        kind = 'array'
    elif isinstance(value, bool):
        kind = 'boolean'
    elif value is None:
        kind = 'null'
    else:
        kind = 'number' if isinstance(value, Number) else 'string'
    out.append(('next', kind, None if name is None else name.encode('utf-8', 'replace')))
    if kind == 'object':
        for member, sub in value:
            expected_events(sub, member, out)
        out.append(('end', '', None))
    elif kind == 'array':
        for sub in value:
            expected_events(sub, None, out)
        out.append(('end', '', None))
    else:
        out.append(('value', kind, value.encode('utf-8', 'replace') if kind in ('string', 'number') else json.dumps(value).encode()))


def unescape(text):
    def one(match):
        if match[1][:1] == b'x' and len(match[1]) == 3:
            return bytes([int(match[1][1:], 16)])
        return {b'n': b'\n', b'r': b'\r', b't': b'\t'}.get(match[1], match[1])
    return re.sub(rb'\\(x..|.)', one, text)


def trace_events(trace):
    out = []
    for line in trace.split(b'\n'):
        depth = (len(line) - len(line.lstrip())) // 2
        line = line.strip()
        match = re.match(rb'(next|value) 0 (\w+) (-|"(?:[^"\\]|\\.)*")(?: -> ("(?:[^"\\]|\\.)*"))? @', line)
        if match:
            text = match[4] or match[3]
            out.append((match[1].decode(), match[2].decode(), None if text == b'-' else unescape(text[1:-1])))
        elif line.startswith(b'next -1') and depth:
            out.append(('end', '', None))
    return out


def check_json(tool, directories):
    files = sorted(os.path.join(root, name) for directory in directories for root, _, names in os.walk(directory) for name in names if name.endswith('.json'))
    same = rejected = different = 0
    for i in range(0, len(files), 200):
        # The last file is given twice: names are displayed only if there are several files
        names = files[i:i + 200]
        traces = subprocess.run([tool, '--dump', '--mode=tree'] + names + names[-1:], stdout=subprocess.PIPE, check=True).stdout.split(b'#### ')[1:]
        for name, trace in zip(names, traces):
            with open(name, 'rb') as f:
                data = f.read()
            try:
                value = json.loads(data.decode('utf-8-sig'), object_pairs_hook=Object, parse_int=Number, parse_float=Number)
            except (ValueError, RecursionError):
                rejected += 1 # Malformed for Python, the behavior of tfsjson is checked by the expected traces
                continue
            if trace.count(b'\n' + b'  ' * 32): # Deeper than what the trace shows
                rejected += 1
                continue
            if data[-1:].isdigit():
                rejected += 1 # Root number without next byte
                continue
            expected = []
            expected_events(value, None, expected)
            events = trace_events(trace)
            if events == expected:
                same += 1
                continue
            different += 1
            position = next((j for j, (a, b) in enumerate(zip(expected, events)) if a != b), min(len(expected), len(events)))
            print('FAILED: %s, event %d\n    Python:  %s\n    tfsjson: %s' % (name, position, expected[position:position + 1], events[position:position + 1]))
    print('Files: %d same as Python, %d not compared, %d different' % (same, rejected, different))
    return 1 if different or not same else 0


def main(args):
    if len(args) >= 3 and args[0] == 'check-json':
        return check_json(args[1], args[2:])
    if 2 <= len(args) <= 4 and args[0] in ('xml', 'malformed', 'json'):
        generate(args[0], args[1], int(args[2]) if len(args) > 2 else 2000, int(args[3]) if len(args) > 3 else 1)
        return 0
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

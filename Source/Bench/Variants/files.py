# Contents close to real ones: files of the other projects, and other layouts of the same data
import json, os, random, shutil, sys
O, D = sys.argv[1], sys.argv[2]
os.makedirs(D, exist_ok=True)
def write(name, text):
    with open(os.path.join(D, name), "w", encoding="utf-8", newline="") as f:
        f.write(text)
if sys.argv[3] == "json":
    for n in ("twitter", "citm_catalog", "recipe_book"):
        shutil.copy(O + "/simdjson/jsonexamples/" + n + ".json", D)
    t = json.load(open(O + "/simdjson/jsonexamples/twitter.json", encoding="utf-8"))
    write("twitter_4.json", json.dumps(t, indent=4, ensure_ascii=False))
    write("twitter_c.json", json.dumps(t, separators=(",", ":"), ensure_ascii=False))
    random.seed(1)
    words = "time person year way day thing man world life hand part child eye woman place work week case point government company number group problem fact".split()
    text = lambda n: " ".join(random.choice(words) for _ in range(n))
    books = [{"id": i, "lang": "en", "available": True, "title": text(random.randint(2, 6)), "author": text(2), "year": random.randint(1900, 2024), "price": random.randint(0, 99) + 0.5,
              "tags": [text(1) for _ in range(random.randint(1, 4))], "summary": text(random.randint(10, 49))} for i in range(1, 251)]
    write("tab.json", json.dumps(books, indent="\t"))
    write("crlf.json", json.dumps(books, indent=2).replace("\n", "\r\n"))
    write("quatre.json", json.dumps(books, indent=4))
    write("ligne.json", json.dumps(books))
    write("geo.json", json.dumps({"type": "Polygon", "coordinates": [[[round(random.uniform(-180, 180), 6), round(random.uniform(-90, 90), 6)] for _ in range(20)] for _ in range(60)]}, indent=2))
else:
    for n, s in {"comps": "libxml2/test/relaxng/comps_0.xml", "nvdcve": "libxml2/test/schemas/nvdcve_0.xml", "rng": "libxml2/test/relaxng/docbook.rng", "docbook": "libxml2/test/relaxng/docbook_0.xml",
                 "spec": "libxml2/test/valid/REC-xml-19980210.xml", "att4": "libxml2/test/att4", "svg3": "libxml2/test/svg3", "dream": "tinyxml2/resources/dream.xml"}.items():
        shutil.copy(O + "/" + s, D + "/" + n + ".xml")
    for n, s in {"nes96": "nes96.xml", "recset": "recset.xml", "wordnet": "wordnet_glossary-20010201.rdf"}.items():
        with open(O + "/expat/testdata/largefiles/" + s, "rb") as f, open(D + "/" + n + ".xml", "wb") as g:
            g.write(f.read(1500000))
    random.seed(1)
    b = []
    for c in range(1, 11):
        b.append('        <audioChannelFormat audioChannelFormatID="AC_0003%04X" audioChannelFormatName="Object %d" typeLabel="0003" typeDefinition="Objects">\n' % (c, c))
        for i in range(1, 65):
            b.append('          <audioBlockFormat audioBlockFormatID="AB_0003%04X_%08X" rtime="00:00:%08.5f" duration="00:00:00.02000">\n            <cartesian>1</cartesian>\n' % (c, i, i * 0.02))
            for a in "XYZ":
                b.append('            <position coordinate="%s">%f</position>\n' % (a, random.uniform(-2, 2) if a != "Z" else 0))
            b.append('            <gain>1.000000</gain>\n            <jumpPosition interpolationLength="0.005000">1</jumpPosition>\n          </audioBlockFormat>\n')
        b.append('        </audioChannelFormat>\n')
    write("adm.xml", '<?xml version="1.0" encoding="UTF-8"?>\n<ebuCoreMain xmlns="urn:ebu:metadata-schema:ebucore">\n  <coreMetadata>\n    <format>\n      <audioFormatExtended version="ITU-R_BS.2076-2">\n'
          + "".join(b) + '      </audioFormatExtended>\n    </format>\n  </coreMetadata>\n</ebuCoreMain>\n')

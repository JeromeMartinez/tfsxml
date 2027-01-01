# Benchmark of tfsxml and tfsjson, and comparison with other libraries (see README.md)
# The library does not need this file

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
B         = build
O         = $(B)/others
SECTIONS  = -ffunction-sections -fdata-sections
XML       = -DFORMAT='"xml.h"' -I.. $(B)/tfsxml.o
JSON      = -DFORMAT='"json.h"' -I.. $(B)/tfsjson.o
# Objects are linked only if they are used, this is needed for the measure of the size
XML_OTHERS  = -DBENCH_OTHERS -DXML_STATIC -DLIBXML_STATIC -I$(O) -I$(O)/libxml2/include -I$(O)/libxml2-build \
              $(B)/xml.a $(O)/expat-build/libexpat.a $(O)/libxml2-build/libxml2.a -lm
JSON_OTHERS = -DBENCH_OTHERS -DNDEBUG -I$(O) $(B)/json.a
# Names of the contents of generate_other() in xml.h and json.h
XML_CONTENTS  = Attributes "Small elements"
JSON_CONTENTS = Numbers "Small objects"

# 1 GB is too much for some machines: use "make bench-others HUGE=" if there is less than 16 GB of memory
bench-xml bench-json: export HUGE ?= 1

export CC CXX CFLAGS CXXFLAGS

.PHONY: bench bench-others bench-xml bench-json clean

bench: $(B)/tfsxml.o $(B)/tfsjson.o
	sh bench.sh $(B)/xml 2 $(XML_CONTENTS) "" $(XML)
	sh bench.sh $(B)/json 2 $(JSON_CONTENTS) "" $(JSON)

# Download, build and compare other libraries
bench-others: bench-xml bench-json

bench-xml: $(O)/ready $(B)/tfsxml.o
	$(CXX) $(CXXFLAGS) $(SECTIONS) -Dtinyxml2=tfsxml_tinyxml2 -I.. -c ../tfsxml/tfsxml_tinyxml2.cpp -o $(B)/tfsxml_tinyxml2.o
	rm -f $(B)/xml.a
	$(AR) rcs $(B)/xml.a $(B)/tfsxml.o $(B)/tfsxml_tinyxml2.o $(O)/tinyxml2.o $(O)/pugixml.o
	$(CXX) -std=c++17 $(CXXFLAGS) behavior.cpp $(filter-out %.o,$(XML)) $(XML_OTHERS) -o $(B)/behavior-xml
	mkdir -p $(B)/xml
	sh size.sh $(B)/xml 8 $(filter-out %.o,$(XML)) $(XML_OTHERS) > $(B)/sizes-xml.txt
	sh bench.sh $(B)/xml 8 $(XML_CONTENTS) $(B)/sizes-xml.txt $(filter-out %.o,$(XML)) $(XML_OTHERS)
	$(B)/behavior-xml > $(B)/behavior-xml.txt

bench-json: $(O)/ready $(B)/tfsjson.o
	$(CXX) $(CXXFLAGS) $(SECTIONS) -DTFSJSON_SIMDJSON_NAMESPACE=tfsjson_simdjson -I.. -c ../tfsjson/tfsjson_simdjson.cpp -o $(B)/tfsjson_simdjson.o
	rm -f $(B)/json.a
	$(AR) rcs $(B)/json.a $(B)/tfsjson.o $(B)/tfsjson_simdjson.o $(O)/cjson.o $(O)/yyjson.o $(O)/simdjson.o
	$(CXX) -std=c++17 $(CXXFLAGS) behavior.cpp $(filter-out %.o,$(JSON)) $(JSON_OTHERS) -o $(B)/behavior-json
	mkdir -p $(B)/json
	sh size.sh $(B)/json 13 $(filter-out %.o,$(JSON)) $(JSON_OTHERS) > $(B)/sizes-json.txt
	sh bench.sh $(B)/json 13 $(JSON_CONTENTS) $(B)/sizes-json.txt $(filter-out %.o,$(JSON)) $(JSON_OTHERS)
	$(B)/behavior-json > $(B)/behavior-json.txt

$(B)/tfsxml.o: ../tfsxml/tfsxml.c ../tfsxml/tfsxml.h | $(B)
	$(CC) $(CFLAGS) $(SECTIONS) -c $< -o $@

$(B)/tfsjson.o: ../tfsjson/tfsjson.c ../tfsjson/tfsjson.h | $(B)
	$(CC) $(CFLAGS) $(SECTIONS) -c $< -o $@

$(O)/ready: get-others.sh | $(B)
	sh get-others.sh $(O)
	touch $@

$(B):
	mkdir -p $(B)

clean:
	rm -rf $(B)

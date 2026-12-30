#!/bin/sh
# Sizes with and without the workaround of the linker for Cortex-A53, from Source/Bench
set -e
export CC=gcc CXX=g++ CFLAGS=-O2 CXXFLAGS=-O2
make -s build/others/ready build/tfsxml.o build/tfsjson.o > /dev/null 2>&1
make -n bench-xml bench-json | grep -v "sh bench.sh\|behavior" > build/steps.sh
sh -e build/steps.sh
sed 's/^\$CXX \$Option -E.*/Option=/' size.sh > size0.sh
grep "size.sh" build/steps.sh | sed 's/size\.sh/size0.sh/; s/sizes-/sizes0-/' > build/steps0.sh
sh -e build/steps0.sh
for f in xml json; do paste build/sizes0-$f.txt build/sizes-$f.txt | awk -v f=$f '{ print "REF " f " " NR - 1 " with " $1 " without " $2 " difference " $1 - $2 }'; done
# Previous version of the layer
g++ -O2 -ffunction-sections -fdata-sections -Dtinyxml2=tfsxml_tinyxml2 -ILayer/old -I.. -I../tfsxml -c Layer/old/tfsxml/tfsxml_tinyxml2.cpp -o build/tfsxml_tinyxml2.o
rm -f build/xml.a; ar rcs build/xml.a build/tfsxml.o build/tfsxml_tinyxml2.o build/others/tinyxml2.o build/others/pugixml.o
for i in size.sh size0.sh; do grep "size.sh" build/steps.sh | grep xml.h | sed "s/size\.sh/$i/; s/xml 8 /xml 3 -ILayer\/old /; s/sizes-/old-/" > build/old.sh; sh -e build/old.sh; echo "REF old layer $i $(sed -n 3p build/old-xml.txt)"; done

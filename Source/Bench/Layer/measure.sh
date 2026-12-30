#!/bin/sh
# tinyxml2 layer before (old) and after (new) the change, from Source/Bench
set -e
O=build/others
SECTIONS="-ffunction-sections -fdata-sections"
make -s CC=gcc CXX=g++ build/others/ready build/tfsxml.o > /dev/null 2>&1
for v in old new; do
    d=build/$v; mkdir -p $d
    i=..; [ $v = old ] && i=Layer/old
    g++ -O2 $SECTIONS -Dtinyxml2=tfsxml_tinyxml2 -I$i -I.. -I../tfsxml -c $i/tfsxml/tfsxml_tinyxml2.cpp -o $d/layer.o
    rm -f $d/xml.a; ar rcs $d/xml.a build/tfsxml.o $d/layer.o $O/tinyxml2.o $O/pugixml.o
    b() { g++ -std=c++17 -O2 "$@" -DFORMAT='"xml.h"' -I$i -I.. -DBENCH_OTHERS -DXML_STATIC -DLIBXML_STATIC -I$O -I$O/libxml2/include -I$O/libxml2-build $d/xml.a $O/expat-build/libexpat.a $O/libxml2-build/libxml2.a -lm; }
    b -DLIBRARY=2 bench.cpp -o $d/bench
    b $SECTIONS -DLIBRARY=2 size.cpp -Wl,--gc-sections -o $d/size
    b $SECTIONS -DLIBRARY=-1 size.cpp -Wl,--gc-sections -o $d/empty
    echo "REF $v size $(($(size $d/size | awk 'NR == 2 { print $1 + $2 }') - $(size $d/empty | awk 'NR == 2 { print $1 + $2 }')))"
done
for r in 0 1 0 1 0 1; do for v in old new; do echo "REF $v $r $(build/$v/bench $r | cut -f2- | tr '\t' ' ')"; done; done
for v in old new; do echo "REF $v memory $(build/$v/bench memory 0) $(build/$v/bench memory 1)"; done
for r in 1 2; do for v in old new; do echo "REF $v huge $(build/$v/bench huge)"; done; done

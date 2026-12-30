#!/bin/bash
# yyjson et tfsjson dans la meme mesure, et compteurs du processeur
cd "$(dirname "$0")"; O=../build/others; mkdir -p $O; git init -q $O/yyjson; git -C $O/yyjson fetch -q --depth 1 https://github.com/ibireme/yyjson.git 6447536015f3d600f3d65323b10976103b337ca7; git -C $O/yyjson checkout -q FETCH_HEAD
gcc -O2 -c $O/yyjson/src/yyjson.c -o y.o
for l in 9 10; do g++ -std=c++17 -O2 -DLIBRARY=$l -DBENCH_OTHERS -DFORMAT='"json.h"' -I../.. -I.. -I$O loop.cpp y.o -o r$l; done
for v in n0 n3; do gcc -O2 -I$v -c $v/tfsjson/tfsjson.c -o $v.o; g++ -std=c++17 -O2 -DLIBRARY=0 -DFORMAT='"json.h"' -I$v -I.. loop.cpp $v.o -o r$v; done
sudo apt-get install -y -q linux-tools-$(uname -r) linux-tools-common > /dev/null 2>&1; sudo sysctl -q kernel.perf_event_paranoid=-1
gcc -O2 -g -In3 -c n3/tfsjson/tfsjson.c -o g.o; g++ -g -std=c++17 -O2 -DLIBRARY=0 -DFORMAT='"json.h"' -In3 -I.. loop.cpp g.o -o rg
for p in rg r10; do perf record -q -e instructions -o $p.data ./$p 2 102400 1000 2>/dev/null; echo "REF == $p"; perf report -i $p.data --stdio --sort symbol 2>/dev/null | grep % | head -14 | sed 's/^/REF /'; done
for f in tfsjson_value tfsjson_next tfsjson_to_double; do perf annotate -i rg.data --stdio -s $f --no-source 2>/dev/null | grep -E "^ +[0-9]+\.[0-9]+ " | sed 's/^/REF /'; done

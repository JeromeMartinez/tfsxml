#!/bin/bash
# yyjson et tfsjson dans la meme mesure, et compteurs du processeur
cd "$(dirname "$0")"; O=../build/others; mkdir -p $O; git init -q $O/yyjson; git -C $O/yyjson fetch -q --depth 1 https://github.com/ibireme/yyjson.git 6447536015f3d600f3d65323b10976103b337ca7; git -C $O/yyjson checkout -q FETCH_HEAD
gcc -O2 -c $O/yyjson/src/yyjson.c -o y.o
for l in 9 10; do g++ -std=c++17 -O2 -DLIBRARY=$l -DBENCH_OTHERS -DFORMAT='"json.h"' -I../.. -I.. -I$O loop.cpp y.o -o r$l; done
for v in n0 n3; do gcc -O2 -I$v -c $v/tfsjson/tfsjson.c -o $v.o; g++ -std=c++17 -O2 -DLIBRARY=0 -DFORMAT='"json.h"' -I$v -I.. loop.cpp $v.o -o r$v; done
for k in "-1 1024" "-1 102400" "2 102400"; do for p in r9 r10 rn0 rn3; do b=0; for i in 1 2 3 4 5 6; do x=$(./$p $k 200 2>&1); [ $x -gt $b ] && b=$x; done; echo "REF $k $p $b"; done; done
sudo apt-get install -y -q linux-tools-$(uname -r) linux-tools-common > /dev/null 2>&1; sudo sysctl -q kernel.perf_event_paranoid=-1
for p in r10 rn0 rn3; do for k in -1 2; do perf stat -x, -e cycles,instructions,branch-misses,stall_backend,stall_frontend ./$p $k 102400 1000 2>&1 | sed "s/^/REF $p $k /"; done; done

#!/bin/bash
# measure.sh rounds : tinyxml2 layer with 2 versions of tfsxml.c, 3 alignments, best value
cd "$(dirname "$0")"; B=../..; T=$(mktemp -d); CXX=${CXX:-g++}; CC=${CC:-gcc}
for k in 0 1 2; do echo ".text; .space $((k * 16 + 4)), 0; .p2align 4; .space $((k * 16 + 16)), 0; .section .note.GNU-stack,\"\"" > $T/p$k.s; $CC -c $T/p$k.s -o $T/p$k.o; done
for v in old new; do $CC -O2 -c $v/tfsxml/tfsxml.c -o $T/$v.x.o; $CXX -O2 -Dtinyxml2=tfsxml_tinyxml2 -c $v/tfsxml/tfsxml_tinyxml2.cpp -o $T/$v.l.o
    $CXX -std=c++17 -O2 -DLIBRARY=2 -DFORMAT='"xml.h"' -I$B -I$v -c $B/bench.cpp -o $T/$v.o; for k in 0 1 2; do $CXX $T/p$k.o $T/$v.o $T/$v.l.o $T/$v.x.o -o $T/$v.$k; done; done
: > $T/res; for r in $(seq $1); do for k in 0 1 2; do for v in old new; do echo "$v $($T/$v.$k $((r % 2)) | cut -f2- | tr '\t' ' ')" >> $T/res; done; done; done
awk -v l="old new" '{ for (i = 2; i <= NF; i++) { if ($i > b[$1, i]) b[$1, i] = $i; if (i > n) n = i } } END { c = split(l, a, " "); printf "REF %-4s", ""; split("1Ko 100Ko 10Mo long attr small find", t, " "); for (i = 2; i <= n; i++) printf "%16s", t[i-1]; print ""; for (j = 1; j <= c; j++) { printf "REF %-4s", a[j]; for (i = 2; i <= n; i++) printf "%8.0f (%+5.1f)", b[a[j], i], (b[a[j], i] / b[a[1], i] - 1) * 100; print "" } }' $T/res

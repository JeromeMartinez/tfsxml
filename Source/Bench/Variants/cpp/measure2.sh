#!/bin/bash
# measure2.sh "variants" rounds : program of the JSON benchmark with several versions of tfsjson.h (c: C program, c2 c3 c4: other versions of it, suffix p: C++ program reading the value at a single place), 3 alignments, best value
cd "$(dirname "$0")"; B=../..; T=$(mktemp -d); CXX=${CXX:-g++}; CC=${CC:-gcc}
for k in 0 1 2; do echo ".text; .space $((k * 16 + 4)), 0; .p2align 4; .space $((k * 16 + 16)), 0; .section .note.GNU-stack,\"\"" > $T/p$k.s; $CC -c $T/p$k.s -o $T/p$k.o; done
$CC -O2 -c $B/../tfsjson/tfsjson.c -o $T/j.o
for v in $1; do case $v in c) l=0; h=h0; d=$B;; c[2-9]) l=0; h=h0; d=p${v#c};; *p) l=1; h=${v%p}; d=p1;; *v) l=1; h=${v%v}; d=p5;; *) l=1; h=$v; d=$B;; esac
    $CXX -std=c++17 -O2 -DLIBRARY=$l -DFORMAT='"json.h"' -I$d -I$h -c $d/bench.cpp -o $T/$v.o; for k in 0 1 2; do $CXX $T/p$k.o $T/$v.o $T/j.o -o $T/$v.$k; done; done
: > $T/res; for r in $(seq $2); do for k in 0 1 2; do for v in $1; do echo "$v $($T/$v.$k $((r % 2)) | cut -f2- | tr '\t' ' ')" >> $T/res; done; done; done
awk -v l="$1" '{ for (i = 2; i <= NF; i++) { if ($i > b[$1, i]) b[$1, i] = $i; if (i > n) n = i } } END { c = split(l, a, " "); printf "REF %-4s", ""; split("1Ko 100Ko 10Mo long num small find", t, " "); for (i = 2; i <= n; i++) printf "%16s", t[i-1]; print ""; for (j = 1; j <= c; j++) { printf "REF %-4s", a[j]; for (i = 2; i <= n; i++) printf "%8.0f (%+5.1f)", b[a[j], i], (b[a[j], i] / b[a[1], i] - 1) * 100; print "" } }' $T/res

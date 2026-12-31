#!/bin/bash
# cpp.sh "variantes du .h" tours fichier.c : programme C++ du banc d'essai avec chaque .h, et programme C (c). Meilleure valeur, 3 alignements du code
cd "$(dirname "$0")/.."; B=build/cpp; mkdir -p $B
for k in 0 1 2; do echo ".text; .space $((k * 16 + 4)), 0; .p2align 4; .space $((k * 16)), 0" > $B/p$k.s; gcc -c $B/p$k.s -o $B/p$k.o; done
gcc -O2 $CF -I../tfsjson -c Variants/json/$3.c -o $B/j.o
g++ -std=c++17 -O2 -DLIBRARY=0 '-DFORMAT="json.h"' -I.. -I. -c bench.cpp -o $B/c.o &
for v in $1; do g++ -std=c++17 -O2 -DLIBRARY=1 '-DFORMAT="json.h"' -IVariants/cpp/$v -I. -c bench.cpp -o $B/$v.o & done; wait
for k in 0 1 2; do for v in $1 c; do g++ $B/p$k.o $B/$v.o $B/j.o -o $B/$v.$k; done; done
for r in $(seq $2); do for k in 0 1 2; do for v in $1 c; do echo "$v $($B/$v.$k $((r % 2)) | cut -f2- | tr '\t' ' ')"; done; done; done | awk '{if(!($1 in n)){o[++m]=$1; n[$1]=NF} for(i=2;i<=NF;i++)if($i>b[$1,i])b[$1,i]=$i} END{printf "REF %-6s %14s%14s%14s%14s%14s%14s%14s\n","","1Ko","100Ko","10Mo","longs","nombres","petits","find"; for(j=1;j<=m;j++){k=o[j]; printf "REF %-6s",k; for(i=2;i<=n[k];i++)printf " %6d (%+4.1f)",b[k,i],100*(b[k,i]/b[o[1],i]-1); print ""}}'

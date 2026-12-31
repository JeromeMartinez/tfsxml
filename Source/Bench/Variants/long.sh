#!/bin/bash
# long.sh "variantes" tours : programme C du banc d'essai avec chaque variante, et RapidJSON SAX en place. Meilleure valeur, 2 alignements du code
cd "$(dirname "$0")/.."; B=build/long; mkdir -p $B/o
[ -d $B/o/rapidjson ] || { git init -q $B/o/rapidjson; git -C $B/o/rapidjson fetch -q --depth 1 https://github.com/Tencent/rapidjson.git $(sed -n 's/^get rapidjson[^ ]* *[^ ]* \([0-9a-f]*\).*/\1/p' get-others.sh); git -C $B/o/rapidjson -c advice.detachedHead=false checkout -q FETCH_HEAD; }
for v in $1; do for k in 0 1; do
    { echo "__asm__(\".section .text.a_pad,\\\"ax\\\"\\n.globl tfs_pad\\ntfs_pad:\\n.skip $((32*k+16)), 0\\n.text\");"; cat Variants/json/$v.c; } > $B/$v.$k.c
    { gcc -O2 $CF -ffunction-sections -I../tfsjson -c $B/$v.$k.c -o $B/$v.$k.o && g++ -std=c++17 -O2 -DLIBRARY=0 '-DFORMAT="json.h"' -I.. -I. bench.cpp $B/$v.$k.o -Wl,-u,tfs_pad -o $B/$v.$k; } &
done; done; wait
g++ -std=c++17 -O2 -DNDEBUG -DLIBRARY=7 -DBENCH_OTHERS '-DFORMAT="json.h"' -I.. -I. -I$B/o bench.cpp -Wl,--gc-sections -o $B/RJ.0 && cp $B/RJ.0 $B/RJ.1
for r in $(seq $2); do for k in 0 1; do for v in $1 RJ; do echo "$v $($B/$v.$k $((r % 2)) | cut -f2- | tr '\t' ' ')"; done; done; done | awk '{if(!($1 in n)){o[++m]=$1; n[$1]=NF} for(i=2;i<=NF;i++)if($i>b[$1,i])b[$1,i]=$i} END{printf "REF %-6s %14s%14s%14s%14s%14s%14s%14s\n","","1Ko","100Ko","10Mo","longs","nombres","petits","find"; for(j=1;j<=m;j++){k=o[j]; printf "REF %-6s",k; for(i=2;i<=n[k];i++)printf " %6d (%+4.1f)",b[k,i],100*(b[k,i]/b[o[1],i]-1); print ""}}'

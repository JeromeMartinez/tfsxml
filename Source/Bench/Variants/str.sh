#!/bin/bash
# str.sh tours : cout d'un std::string pour chaque valeur (str) ou d'un std::string garde (string) par rapport au tampon (buffer), JSON et XML. A lancer dans Source/Bench
set -e; B=build/strm; mkdir -p $B
for X in json xml; do
    gcc -O2 -ffunction-sections -fdata-sections -c ../tfs$X/tfs$X.c -o $B/$X.o
    for v in buffer string str; do
        mkdir -p $B/$X$v; cp bench.cpp common.h $B/$X$v/
        case $v in buffer) cp $X.h $B/$X$v/;; string) sed "s/tfs$X::buffer/std::string/" $X.h > $B/$X$v/$X.h;; str) sed "s/\.view(Decoded)/.str()/" $X.h > $B/$X$v/$X.h;; esac
        for k in 0 1 2; do
            printf '.text\n.p2align 6\n.skip %d\n.section .note.GNU-stack,"",%%progbits\n' $((k * 16 + 16)) > $B/p$k.s; gcc -c $B/p$k.s -o $B/p$k.o
            g++ -std=c++17 -O2 -DLIBRARY=1 "-DFORMAT=\"$X.h\"" -I.. $B/$X$v/bench.cpp $B/p$k.o $B/$X.o -o $B/$X$v/b$k 2> /dev/null &
        done; wait
    done
    for r in $(seq $1); do for k in 0 1 2; do for v in buffer string str; do echo "$v $($B/$X$v/b$k $((r % 2)) | cut -f2- | tr '\t' ' ')"; done; done; done | awk -v x=$X '{if(!($1 in n)){o[++m]=$1; n[$1]=NF} for(i=2;i<=NF;i++)if($i>b[$1,i])b[$1,i]=$i} END{printf "REF %-7s%14s%14s%14s%14s%14s%14s%14s\n",x,"1Ko","100Ko","10Mo","longs","nombres","petits","find"; for(j=1;j<=m;j++){k=o[j]; printf "REF %-7s",k; for(i=2;i<=n[k];i++)printf " %6d (%+4.1f)",b[k,i],100*(b[k,i]/b[o[1],i]-1); print ""}}'
done

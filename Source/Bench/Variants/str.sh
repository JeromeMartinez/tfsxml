#!/bin/bash
# str.sh json|xml : couche C++ avec view() puis str(), meilleure valeur de 6 lancements
cd "$(dirname "$0")/.."; F=$1; B=build/str$F; mkdir -p $B
gcc -O2 -c ../tfs$F/tfs$F.c -o $B/c.o
for v in view str; do
    [ $v = view ] && H=$F.h || H=Variants/str/$F.h
    g++ -std=c++17 -O2 -DLIBRARY=1 "-DFORMAT=\"$H\"" -I.. -I. bench.cpp $B/c.o -o $B/$v || exit 1
done
for r in 0 1 0 1 0 1; do for v in view str; do echo "$v $($B/$v $r | cut -f2- | tr '\t' ' ')"; done; done | awk '{for(i=2;i<=NF;i++)if($i>b[$1,i])b[$1,i]=$i; n=NF} END{for(k=1;k<=2;k++){v=k==1?"view":"str"; printf "REF %-6s",v; for(i=2;i<=n;i++)printf "%7d",b[v,i]; print ""} printf "REF ecart "; for(i=2;i<=n;i++)printf "%6.0f%%",100*(b["str",i]/b["view",i]-1); print ""}'

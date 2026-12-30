#!/bin/bash
# learn.sh json|xml "variants" "others" "contents" : identical documents, then different ones (the processor can not learn the lengths). After measure.sh
cd "$(dirname "$0")/.."; F=$1; V=Variants/$F; B=build/learn$F; mkdir -p $B; OB=build/others; H=Variants/learn; DF="-DFORMAT=\"$F.h\""
[ $F = json ] && O="$OB/simdjson.o $OB/yyjson.o $OB/cjson.o" || O="$OB/tinyxml2.o $OB/pugixml.o"
for v in $2; do gcc -O2 $CF -I$V -c $V/$v.c -o $B/$v.o && g++ -std=c++17 -O2 -DLIBRARY=0 "$DF" -I$H -I.. $H/learn.cpp $B/$v.o -o $B/$v & done; wait
for k in $3; do g++ -std=c++17 -O2 -DLIBRARY=$k "$DF" -DBENCH_OTHERS -DNDEBUG -I$H -I.. -I$OB -I$OB/pugixml/src $H/learn.cpp $O -Wl,--gc-sections -o $B/other$k & done; wait
P="$2"; for k in $3; do P="$P other$k"; done
for r in 1 2 3; do for c in $4; do for p in $P; do echo "$c $p $($B/$p $c 0.2)"; done; done; done | awk '{k=$1" "$2; if(!(k in a)){o[++n]=k} if($3>a[k])a[k]=$3; if($4>b[k])b[k]=$4} END {for(i=1;i<=n;i++){k=o[i]; split(k,t," "); if(t[1]!=l){printf "%sREF L_%-10s",(l==""?"":"\n"),t[1]; l=t[1]} printf "  %s %d/%d",t[2],a[k],b[k]} print ""}'

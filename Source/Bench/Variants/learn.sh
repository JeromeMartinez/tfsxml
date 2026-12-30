#!/bin/bash
# learn.sh "variants" "others" "contents" : 64 identical documents, then 64 different ones (the processor can not learn the lengths). After measure.sh json
cd "$(dirname "$0")/.."; B=build/learn; mkdir -p $B; OB=build/others; H=Variants/learn
for v in $1; do ( O=; [ "${v%@na}" = $v ] || O=-DTFSJSON_NO_AVX2; gcc -O2 $CF $O -IVariants/json -c Variants/json/${v%@na}.c -o $B/$v.o && g++ -std=c++17 -O2 -DLIBRARY=0 -I$H -I.. $H/learn.cpp $B/$v.o -o $B/$v ) & done; wait
for k in $2; do g++ -std=c++17 -O2 -DLIBRARY=$k -DBENCH_OTHERS -DNDEBUG -I$H -I.. -I$OB $H/learn.cpp $OB/{simdjson,yyjson,cjson}.o -o $B/other$k & done; wait
P="$1"; for k in $2; do P="$P other$k"; done
for r in 1 2 3; do for c in $3; do for p in $P; do echo "$c $p $($B/$p $c 0.2)"; done; done; done | awk '{k=$1" "$2; if(!(k in a)){o[++n]=k} if($3>a[k])a[k]=$3; if($4>b[k])b[k]=$4} END {for(i=1;i<=n;i++){k=o[i]; split(k,t," "); if(t[1]!=l){printf "%sREF L_%-10s",(l==""?"":"\n"),t[1]; l=t[1]} printf "  %s %d/%d",t[2],a[k],b[k]} print ""}'

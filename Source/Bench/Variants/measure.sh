#!/bin/bash
# measure.sh json|xml "variants" "contents" "files" rounds "others": average of the best speeds with 4 alignments of the code. Each line starts with REF
cd "$(dirname "$0")/.."; F=$1; V=Variants/$F; B=build/v$F$TAG; mkdir -p $B build/others; CC=${CC:-gcc}; L=tfs$F
echo "REF $F $TAG $(lscpu | grep -m1 'Model name' | sed 's/.*: *//') $($CC --version | head -1)"
Get() { ( cd build/others; get() { [ -d "$1" ] && return; git init -q "$1"; git -C "$1" fetch -q --depth 1 "https://github.com/$2.git" "$3"; git -C "$1" -c advice.detachedHead=false checkout -q FETCH_HEAD; }
    eval "$(sed -n "s/^get \($1\) .*/&/p" ../../get-others.sh | sed 's/#.*//')" ) }
if [ $F = json ]; then Get 'rapidjson\|nlohmann\|simdjson\|yyjson\|cjson\|jsmn'; else Get 'tinyxml2\|libxml2\|expat\|pugixml'; fi
[ -d $B/f ] || python3 Variants/files.py build/others $B/f $F
if [ -n "$6" ]; then
    ( cd build/others; S="-ffunction-sections -fdata-sections"
    if [ $F = json ]; then [ -f yyjson.o ] || { g++ -std=c++17 -O2 $S -c simdjson/singleheader/simdjson.cpp -o simdjson.o & gcc -O2 $S -c yyjson/src/yyjson.c -o yyjson.o & gcc -O2 $S -c cjson/cJSON.c -o cjson.o & wait; }
    else g++ -O2 $S -c tinyxml2/tinyxml2.cpp -o tinyxml2.o & g++ -O2 $S -c pugixml/src/pugixml.cpp -o pugixml.o & wait; fi )
    for v in $6; do g++ -std=c++17 -O2 -DLIBRARY=$v -DFORMAT="\"$F.h\"" -DBENCH_OTHERS -DNDEBUG -I.. -I. -Ibuild/others -Ibuild/others/pugixml/src Variants/one.cpp $([ $F = json ] && echo build/others/{simdjson,yyjson,cjson}.o || echo build/others/{tinyxml2,pugixml}.o) -Wl,--gc-sections -o $B/$v.x & done; wait
fi
for v in $2; do for k in 0 1 2 3; do ( b=$B/$v.$k
    O=; [ "${v%@na}" = $v ] || O="-DTFSJSON_NO_AVX2 -DTFSXML_NO_AVX2"
    { echo "__asm__(\".section .text.a_pad,\\\"ax\\\"\\n.globl ${L}_pad\\n${L}_pad:\\n.skip $((16*k+16)), 0\\n.text\");"; cat $V/${v%@na}.c; } > $b.c
    $CC -O2 -ffunction-sections -fdata-sections $CF $O -I$V -c $b.c -o $b.o && g++ -std=c++17 -O2 -DLIBRARY=0 -DFORMAT="\"$F.h\"" -I.. -I. Variants/one.cpp $b.o -Wl,-u,${L}_pad -o $b ) & done; wait; done
A="$3"; for f in $4; do A="$A $B/f/$f.$F"; done
for r in $(seq ${5:-3}); do for c in $A; do for k in 0 1 2 3; do for v in $2; do echo "$c $v $k $($B/$v.$k $c ${T:-0.06})"; done; done; for v in $6; do echo "$c other$v 0 $($B/$v.x $c 0.15)"; done; done; done | awk '{sub(/^.*\/f\//,""); sub(/\.(json|xml) /," "); k=$1" "$2; if(!(k in n)){o[++m]=k; n[k]=0} if(!((k,$3) in b))n[k]++; if($4>b[k,$3])b[k,$3]=$4; if($2 !~ /other/){if(!($1 in sum))sum[$1]=$5; else if(sum[$1]!=$5)bad=bad" "k}} END {for(i=1;i<=m;i++){k=o[i]; s=0; for(x=0;x<4;x++)s+=b[k,x]; s/=n[k]; split(k,t," "); if(t[1]!=last){printf "%sREF %-12s",(last==""?"":"\n"),t[1]; last=t[1]; b0=s; nf++} printf "  %s %.0f (%+.1f%%)", t[2], s, (s/b0-1)*100; g[t[2]]+=log(s/b0)} printf "\nREF %-12s","mean"; for(i=1;i<=m;i++){split(o[i],t," "); if(!(t[2] in w)){w[t[2]]=1; printf "  %s %+.1f%%", t[2], (exp(g[t[2]]/nf)-1)*100}} print ""; if(bad!="")print "REF DIFFERENT RESULTS:"bad}'

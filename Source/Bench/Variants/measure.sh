#!/bin/bash
# measure.sh "variants" "contents" rounds "others": average of the best speeds with 4 alignments of the code. Each line starts with REF
cd "$(dirname "$0")/.."; V=Variants; B=build/v; mkdir -p $B; CC=${CC:-gcc}
echo "REF $(lscpu | grep -m1 'Model name' | sed 's/.*: *//') $($CC --version | head -1)"
Out() { # others: JSON libraries only
    mkdir -p build/others; ( cd build/others
    get() { git init -q "$1"; git -C "$1" fetch -q --depth 1 "https://github.com/$2.git" "$3"; git -C "$1" -c advice.detachedHead=false checkout -q FETCH_HEAD; }
    eval "$(sed -n 's/^get \(rapidjson\|nlohmann\|simdjson\|yyjson\|cjson\|jsmn\) .*/&/p' ../../get-others.sh | sed 's/#.*//')"
    S="-ffunction-sections -fdata-sections"
    g++ -std=c++17 -O2 $S -c simdjson/singleheader/simdjson.cpp -o simdjson.o & gcc -O2 $S -c yyjson/src/yyjson.c -o yyjson.o & gcc -O2 $S -c cjson/cJSON.c -o cjson.o & wait )
    for v in $1; do g++ -std=c++17 -O2 -DLIBRARY=$v -DFORMAT='"json.h"' -DBENCH_OTHERS -DNDEBUG -I.. -I. -Ibuild/others $V/one.cpp build/others/{simdjson,yyjson,cjson}.o -Wl,--gc-sections -o $B/$v.x & done; wait
}
[ -z "$4" ] || Out "$4"
for v in $1; do for k in 0 1 2 3; do ( b=$B/$v.$k
    { echo "__asm__(\".section .text.a_pad,\\\"ax\\\"\\n.globl tfsjson_pad\\ntfsjson_pad:\\n.skip $((16*k+16)), 0\\n.text\");"; cat $V/$v.c; } > $b.c
    $CC -O2 -ffunction-sections -fdata-sections $CF -I$V -c $b.c -o $b.o && g++ -std=c++17 -O2 -DLIBRARY=0 -I.. -I. $V/one.cpp $b.o -Wl,-u,tfsjson_pad -o $b ) & done; wait; done
for r in $(seq ${3:-3}); do for c in $2; do for k in 0 1 2 3; do for v in $1; do echo "$c $v $k $($B/$v.$k $c 0.1)"; done; done; for v in $4; do echo "$c other$v 0 $($B/$v.x $c 0.2)"; done; done; done | awk '{k=$1" "$2; if(!(k in n)){o[++m]=k; n[k]=0} if(!((k,$3) in b))n[k]++; if($4>b[k,$3])b[k,$3]=$4} END {for(i=1;i<=m;i++){k=o[i]; s=0; for(x=0;x<4;x++)s+=b[k,x]; s/=n[k]; split(k,t," "); if(t[1]!=last){printf "%sREF %-7s",(last==""?"":"\n"),t[1]; last=t[1]; b0=s} printf "  %s %.0f (%+.1f%%)", t[2], s, (s/b0-1)*100}; print ""}'

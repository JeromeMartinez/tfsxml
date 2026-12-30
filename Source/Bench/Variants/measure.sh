#!/bin/bash
# measure.sh gcc|clang xml|json : speed of several variants, mean of several layouts of the code
cd "$(dirname "$0")"; CC=$1; f=$2; [ $CC = gcc ] && CX=g++ || CX=clang++; LAY=${LAY:-4}; B=..; T=$(mktemp -d)
shuffle() { awk -v seed=$1 'BEGIN{srand(seed)} /^\t\.type\t.*[@%]function/{n=int(rand()*4); if(n) printf "\t.p2align 4\n\t.skip %d\n", 16*n} {print}' $2 > $3; }
U=$(echo tfs$f | tr a-z A-Z)
V=("old:old:" "old-words:old:-D${U}_NO_NEON" "new:new:" "new-words:new:-D${U}_NO_NEON" "hyb8:hyb:-DHYBRID=8" "hyb16:hyb:-DHYBRID=16")
for v in "${V[@]}"; do IFS=: read n d o <<< "$v"; $CC -O2 $o -I$d -S $d/tfs$f/tfs$f.c -o $T/$n.l.s && $CX -std=c++17 -O2 $o -DLIBRARY=0 -DFORMAT="\"$f.h\"" -I$d -I$B -S loop.cpp -o $T/$n.p.s || exit 1
 for i in $(seq $LAY); do shuffle $((i*7+1)) $T/$n.l.s $T/$n.l.$i.s; shuffle $((i*13+5)) $T/$n.p.s $T/$n.p.$i.s; $CX $T/$n.l.$i.s $T/$n.p.$i.s -o $T/$n.$i || exit 1; done; done
printf '%-10s' "$CC $f"; for v in "${V[@]}"; do printf ' %10s' ${v%%:*}; done; echo
for k in "-1 1024" "-1 102400" "1 102400" "2 102400" "0 102400" "-2 102400"; do printf '%-10s' "$k"
 declare -A best; for r in 1 2; do for i in $(seq $LAY); do for v in "${V[@]}"; do n=${v%%:*}; [ $r = 1 ] && best[$n.$i]=0; x=$($T/$n.$i $k 100 2>&1); [ "$x" -gt ${best[$n.$i]} ] && best[$n.$i]=$x; done; done; done
 for v in "${V[@]}"; do n=${v%%:*}; t=0; for i in $(seq $LAY); do t=$((t+${best[$n.$i]})); done; printf ' %10d' $((t/LAY)); done; echo; done
rm -rf $T

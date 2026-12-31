#!/bin/bash
# blv.sh format "variantes" places tours : programme C (L=0) ou C++ (L=1) du banc d'essai ; places des fonctions tirees au hasard (les memes graines pour chaque variante) ; moyenne sur les places du meilleur des tours
B=$PWD; F=$1; shift; cd Variants/$F; mkdir -p a; K=${2:-6}; J=$(nproc); L=${L:-0}
g++ -std=c++17 -O2 $CF -DLIBRARY=$L "-DFORMAT=\"$F.h\"" -I$B/.. -I$B -c $B/bench.cpp -o a/bench$L.o || exit 1
for v in $1; do [ -s a/$v.s ] || gcc -O2 -ffunction-sections $CF -Iv -S v/$v.c -o a/$v.s || exit 1; done
for v in $1; do for k in $(seq 0 $((K-1))); do b=a/$v.$k.$L; echo "python3 ../padv.py a/$v.s $b.s $k && gcc -c $b.s -o $b.o && g++ a/bench$L.o $b.o -o $b && rm -f $b.s $b.o"; done; done | xargs -P $J -d '\n' -n 1 bash -c
for r in $(seq ${3:-1}); do for k in $(seq 0 $((K-1))); do for v in $1; do echo "$v $k $(a/$v.$k.$L $((r % 2)) | cut -f2- | tr '\t' ' ')"; done; done; done | awk '{if(!($1 in n)){o[++m]=$1; n[$1]=NF} K[$2]=1; for(i=3;i<=NF;i++)if($i>b[$1,$2,i])b[$1,$2,i]=$i} END{for(k in K)c++; printf "REF %-7s%20s%20s%20s%20s%20s%20s%20s\n","","1Ko","100Ko","10Mo","longs","valeurs","petits","find"; for(j=1;j<=m;j++){v=o[j]; printf "REF %-7s",v; for(i=3;i<=n[v];i++){s=0;x=0;y=1e9;for(k in K){z=b[v,k,i];s+=z/c;if(z>x)x=z;if(z<y)y=z} a[v,i]=s; printf " %5d (%+5.1f) ±%.1f",s,100*(s/a[o[1],i]-1),50*(x-y)/s} print ""}}'

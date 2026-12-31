#!/bin/bash
# rlj.sh "variantes" places tours : documents JSON de formes variees ; L=0 programme C, 1 C++
B=$PWD; cd Variants/jp; mkdir -p a; [ -d g ] || python3 genj.py g; K=${2:-6}; J=$(nproc); L=${L:-0}
sed "s/lib0::/lib$L::/" multij.cpp > a/multij$L.cpp; g++ -std=c++17 -O2 $CF -DLIBRARY=$L -Iinc -I$B/.. -I$B -c a/multij$L.cpp -o a/multij$L.o || exit 1
for v in $1; do gcc -O2 -ffunction-sections $CF -Iv -S v/$v.c -o a/l_$v.s || exit 1; done
for v in $1; do for k in $(seq 0 $((K-1))); do b=a/r_$v.$k.$L; echo "python3 ../padv.py a/l_$v.s $b.s $k && gcc -c $b.s -o $b.o && g++ a/multij$L.o $b.o -o $b && rm -f $b.s $b.o"; done; done | xargs -r -P $J -d '\n' -n 1 bash -c
F="$(ls g/*.json)"
for r in $(seq ${3:-1}); do for k in $(seq 0 $((K-1))); do for v in $1; do a/r_$v.$k.$L 12 $F | sed "s/^/$v $k /; s/\.json//"; done; done; done | awk '{if(!($3 in fv)){fv[$3]=1; fo[++nf]=$3} if(!($1 in vv)){vv[$1]=1; vo[++nv]=$1} K[$2]=1; if($4>b[$3,$1,$2])b[$3,$1,$2]=$4} END{for(k in K)c++; for(i=1;i<=nf;i++){f=fo[i]; printf "REF %-12s",f; for(j=1;j<=nv;j++){s=0;x=0;y=1e9; for(k in K){z=b[f,vo[j],k]; s+=z/c; if(z>x)x=z; if(z<y)y=z} if(j==1)b0=s; printf "   %s %5d (%+5.1f) ±%.1f",vo[j],s,(s/b0-1)*100,50*(x-y)/s; g[j]+=log(s/b0); if(j==1)n++} print ""} printf "REF %-12s","moyenne"; for(j=1;j<=nv;j++)printf "   %s %+.1f%%",vo[j],(exp(g[j]/n)-1)*100; print ""}'

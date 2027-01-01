# run.sh json|xml "variantes" places tours "options" fichiers
cd "$(dirname "$0")"; f=$1; K=$3; T=$4; O=$5; F=$6; c=decv; [ $f = xml ] && c=decx; V=../$f/v
mkdir -p p; for v in $2; do gcc -O2 -w -ffunction-sections $O -I$V "-DLIB=\"$V/$v.c\"" -S $c.c -o p/$f.$v.s || exit 1; done
for v in $2; do for k in $(seq 0 $((K-1))); do echo "python3 pad.py p/$f.$v.s p/$f.$v.$k.s $k && gcc p/$f.$v.$k.s -lm -o p/$f.$v.$k && rm -f p/$f.$v.$k.s"; done; done | xargs -r -P $(nproc) -d '\n' -n 1 bash -c
for r in $(seq $T); do for k in $(seq 0 $((K-1))); do for v in $2; do echo "$v $k $(p/$f.$v.$k $F)"; done; done; done | awk '{if(!($1 in n)){o[++m]=$1; n[$1]=1} q=$1 SUBSEP $2; if(!(q in b)||$3<b[q])b[q]=$3; if(!(q in c)||$4<c[q])c[q]=$4; K[$2]=1} END{for(k in K)N++; for(i=1;i<=m;i++){v=o[i]; s=t=0; for(k in K){s+=b[v,k]/N; t+=c[v,k]/N} if(i==1){s0=s;t0=t} printf "REF %-6s avec place %6.1f ns (%+5.1f %%)   sans place %6.1f ns (%+5.1f %%)\n",v,s,100*(s0/s-1),t,100*(t0/t-1)}}'

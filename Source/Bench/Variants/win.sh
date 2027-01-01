#!/bin/bash
# win.sh tours : programmes du banc d'essai w/<format>_<variante>_<compilateur>.exe, meilleur des tours, en alternance
n=${1:-4}; for r in $(seq $n); do for p in w/*.exe; do echo "$(basename $p .exe) $(./$p $((r % 2)) | tr -d '\r' | cut -f2- | tr '\t' ' ')"; done; done | awk '{if(!($1 in k)){o[++m]=$1; k[$1]=NF} for(i=2;i<=NF;i++)if($i>b[$1,i])b[$1,i]=$i} END{printf "REF %-16s%8s%8s%8s%8s%8s%8s%8s\n","","1Ko","100Ko","10Mo","longs","valeurs","petits","find"; for(j=1;j<=m;j++){printf "REF %-16s",o[j]; for(i=2;i<=k[o[j]];i++)printf "%8d",b[o[j],i]; print ""}}'

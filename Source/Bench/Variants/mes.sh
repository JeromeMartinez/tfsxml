#!/bin/bash
# mes.sh : toutes les mesures d'une machine
V="T0 E4 E5 E6"; [ "$(uname -m)" = x86_64 ] && V="T0 E5"
bash Variants/bl.sh "$V" 4 2
bash Variants/rl.sh "$V" 4 2 "f2/*.xml"
[ "$(uname -m)" = x86_64 ] || for c in T0 E4; do echo "REF C++ avec $c"; TAG=.$c C=$c bash Variants/cx.sh 1 "h4" 4 2; done
echo "REF C++ avec E5"; C=E5 bash Variants/cx.sh 1 "h0 h4" 4 2
C=E5 bash Variants/cx.sh 2 "L0 Z0" 4 2

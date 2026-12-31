#!/bin/bash
# mes.sh : toutes les mesures d'une machine
V="T0 F0 F1"; [ "$(uname -m)" = x86_64 ] && V="T0 F0"
bash Variants/bl.sh "$V" 4 2
bash Variants/rl.sh "$V" 4 2 "f2/*.xml"
bash Variants/cx.sh 1 "h0 h4" 4 2
bash Variants/cx.sh 2 "L0 Z0" 4 2

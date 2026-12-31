#!/bin/bash
# mes.sh : toutes les mesures d'une machine
V="T0 X0 X1"; [ "$(uname -m)" = x86_64 ] && V="T0 X0"
bash Variants/bl.sh "$V" 4 1
bash Variants/rl.sh "$V" 4 1 "f2/*.xml"
bash Variants/cx.sh 1 "h0 h2" 4 1
bash Variants/cx.sh 2 "L0 S1" 4 2

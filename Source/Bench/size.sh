#!/bin/sh
# Size added to a program by each library (code and data) for reading a whole content, in bytes,
# compared to the same program which does nothing. Unused functions are removed by the linker.
# 1 line per library, in the same order as in xml.h and json.h
# Usage: size.sh <directory of the programs> <count of libraries> <options, objects and libraries...>
set -e
Directory="$1"; Count="$2"; shift 2

build() { # index, options...
    Index=$1; shift
    $CXX -std=c++17 $CXXFLAGS -ffunction-sections -fdata-sections -DLIBRARY="$Index" size.cpp "$@" -Wl,--gc-sections -o "$Directory/size$Index"
    size "$Directory/size$Index" | awk 'NR == 2 { print $1 + $2 }'
}
Empty=$(build -1 "$@")
Index=0
while [ $Index -lt "$Count" ]; do
    echo $(($(build $Index "$@") - Empty))
    Index=$((Index + 1))
done

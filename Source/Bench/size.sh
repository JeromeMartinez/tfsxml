#!/bin/sh
# Size added to a program by each library (code and data) for reading a whole content, in bytes,
# compared to the same program which does nothing. Unused functions are removed by the linker.
# 1 line per library, in the same order as in xml.h and json.h
# Usage: size.sh <directory of the programs> <count of libraries> <options, objects and libraries...>
#        SIZE and SUFFIX in the environment: command and suffix of the file with the code, e.g. llvm-size and .wasm with WebAssembly
set -e
Directory="$1"; Count="$2"; shift 2

# With ARM64, the linker may add 4 KB for avoiding a bug of the Cortex-A53 processors, depending on the position of the code
Option=-mno-fix-cortex-a53-843419
$CXX $Option -E -x c++ /dev/null > /dev/null 2>&1 || Option=

build() { # index, options...
    Index=$1; shift
    $CXX -std=c++17 $CXXFLAGS $Option -ffunction-sections -fdata-sections -DLIBRARY="$Index" size.cpp "$@" -Wl,--gc-sections -o "$Directory/size$Index"
    ${SIZE:-size} "$Directory/size$Index$SUFFIX" | awk 'NR == 2 { print $1 + $2 }'
}
Empty=$(build -1 "$@")
Index=0
while [ $Index -lt "$Count" ]; do
    echo $(($(build $Index "$@") - Empty))
    Index=$((Index + 1))
done

#!/bin/sh
# Download and build the other libraries used by the comparison, each at a fixed commit
# Usage: get-others.sh <directory>
set -e

# Unused functions can be removed by the linker, for the measure of the size
SECTIONS="-ffunction-sections -fdata-sections"

mkdir -p "$1"
cd "$1"

get() { # directory, repository, commit
    [ -d "$1/.git" ] || git init -q "$1"
    git -C "$1" fetch -q --depth 1 "https://github.com/$2.git" "$3"
    git -C "$1" -c advice.detachedHead=false checkout -q FETCH_HEAD
}
get tinyxml2  leethomason/tinyxml2 9148bdf719e997d1f474be6bcc7943881046dba1 # 11.0.0
get pugixml   zeux/pugixml         c8033ce9d039e7f9d134877c363397b3cfe20816 # 1.16
get expat     libexpat/libexpat    bbdb35e85b68284cb20ad8876c56e9b80175babb # 2.11.0
get libxml2   GNOME/libxml2        96498992efa48d52b0e8b83058bd88dbdaf153c1 # 2.15.4
get rapidjson Tencent/rapidjson    297637bc0a0f00dc504dbc1a47ebdaa577f8ae19 # No release since 2016
get nlohmann  nlohmann/json        55f93686c01528224f448c19128836e7df245f72 # 3.12.0
get simdjson  simdjson/simdjson    f86c0e38c6b677358bff7b4dab69ee5b23d6d11e # 5.6.0
get yyjson    ibireme/yyjson       6447536015f3d600f3d65323b10976103b337ca7 # 0.13.0
get cjson     DaveGamble/cJSON     c859b25da02955fef659d658b8f324b5cde87be3 # 1.7.19
get jsmn      zserge/jsmn          25647e692c7906b96ffd2b05ca54c097948e879c # No release since 2019

$CXX $CXXFLAGS $SECTIONS -c tinyxml2/tinyxml2.cpp -o tinyxml2.o
$CXX $CXXFLAGS $SECTIONS -c pugixml/src/pugixml.cpp -o pugixml.o
$CXX -std=c++17 $CXXFLAGS $SECTIONS -c simdjson/singleheader/simdjson.cpp -o simdjson.o
$CC $CFLAGS $SECTIONS -c yyjson/src/yyjson.c -o yyjson.o
$CC $CFLAGS $SECTIONS -c cjson/cJSON.c -o cjson.o

# With their own build system, only the parser. Same optimization as the other ones
cmake_lib() { # directory of the sources, directory of the build, target, options...
    Source=$1; Build=$2; Target=$3; shift 3
    cmake -S "$Source" -B "$Build" -DCMAKE_BUILD_TYPE=None -DCMAKE_C_COMPILER="$CC" -DCMAKE_CXX_COMPILER="$CXX" \
        -DCMAKE_C_FLAGS="$CFLAGS $SECTIONS" -DBUILD_SHARED_LIBS=OFF "$@" > "$Build.log"
    cmake --build "$Build" --target "$Target" -j "$(nproc 2>/dev/null || echo 2)" >> "$Build.log"
}
cmake_lib expat/expat expat-build expat -DEXPAT_SHARED_LIBS=OFF -DEXPAT_BUILD_TOOLS=OFF -DEXPAT_BUILD_EXAMPLES=OFF -DEXPAT_BUILD_TESTS=OFF -DEXPAT_BUILD_DOCS=OFF
Off=
for Option in CATALOG DEBUG HTML ICONV ISO8859X MODULES OUTPUT PATTERN PROGRAMS PUSH REGEXPS SAX1 TESTS THREADS VALID XINCLUDE XPATH; do
    Off="$Off -DLIBXML2_WITH_$Option=OFF"
done
cmake_lib libxml2 libxml2-build LibXml2 $Off

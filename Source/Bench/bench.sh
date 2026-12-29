#!/bin/sh
# Speed and memory of each library, as a table in Markdown format
# Usage: bench.sh <directory of the programs> <count of libraries> <name of the content with values> <name of the content with small items> <file with the sizes of the code or empty> <options, objects and libraries...>
set -e
Directory="$1"; Count="$2"; Values="$3"; Small="$4"; Sizes="$5"; shift 5

mkdir -p "$Directory"
Index=0
while [ $Index -lt "$Count" ]; do
    $CXX -std=c++17 $CXXFLAGS -DLIBRARY=$Index bench.cpp "$@" -o "$Directory/bench$Index"
    Index=$((Index + 1))
done

# Several rounds, so a temporary load of the machine does not penalize a library,
# with 2 ways to manage the memory (see bench.cpp): the best one is kept for each library
: > "$Directory/results.txt"
for Keep in 0 1 0 1; do
    Index=0
    while [ $Index -lt "$Count" ]; do
        Result=$("$Directory/bench$Index" $Keep)
        printf '%s\t%s\n' "$Index" "$Result" >> "$Directory/results.txt"
        Index=$((Index + 1))
    done
done

# Memory with long texts then values, see the list of contents in common.h
: > "$Directory/memory.txt"
Index=0
while [ $Index -lt "$Count" ]; do
    Texts=$("$Directory/bench$Index" memory 0)
    Result=$("$Directory/bench$Index" memory 1)
    printf '%s\t%s\n' "$Texts" "$Result" >> "$Directory/memory.txt"
    Index=$((Index + 1))
done

awk -F '\t' -v count="$Count" -v values="$Values" -v small="$Small" -v sizes="$Sizes" -v memory="$Directory/memory.txt" '
    function times(value) { return value < 0.01 ? "0" : value < 0.05 ? "< 0.1 x" : sprintf("%.1f x", value) }
    { name[$1] = $2; for (i = 3; i <= NF; i++) if ($i + 0 > best[$1, i]) best[$1, i] = $i + 0 }
    END {
        printf "| Library | Mixed, 100 KB | Mixed, 10 MB | Long texts | %s | %s | Find | Memory, long texts | Memory, %s |%s\n", values, small, tolower(values), sizes == "" ? "" : " Extra size |"
        printf "|---|---:|---:|---:|---:|---:|---:|---:|---:|%s\n", sizes == "" ? "" : "---:|"
        for (l = 0; l < count; l++) {
            printf "| %s |", name[l]
            for (i = 3; i <= 8; i++)
                printf " %d |", best[l, i]
            getline line < memory
            split(line, used, "\t")
            printf " %s | %s |", times(used[1] + 0), times(used[2] + 0)
            if (sizes != "" && (getline size < sizes) > 0)
                printf " %.1f KB |", size / 1000
            print ""
        }
        print ""
    }' "$Directory/results.txt"

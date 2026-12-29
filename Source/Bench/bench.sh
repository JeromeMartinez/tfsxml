#!/bin/sh
# Speed and memory of each library, as tables in Markdown format
# Usage: bench.sh <directory of the programs> <count of libraries> <names of the other contents> <file with the sizes of the code or empty> <options, objects and libraries...>
set -e
Directory="$1"; Count="$2"; Contents="$3"; Sizes="$4"; shift 4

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

awk -F '\t' -v count="$Count" -v contents="$Contents" -v sizes="$Sizes" '
    { name[$1] = $2; for (i = 3; i <= NF; i++) if (i == 7 || $i + 0 > best[$1, i]) best[$1, i] = $i + 0 }
    END {
        printf "| Library | Read, 1 KB | Read, 100 KB | Read, 10 MB | Find, 10 MB | Memory |%s\n", sizes == "" ? "" : " Extra size |"
        printf "|---|---:|---:|---:|---:|---:|%s\n", sizes == "" ? "" : "---:|"
        for (l = 0; l < count; l++) {
            printf "| %s | %d | %d | %d | %d | %s |", name[l], best[l, 3], best[l, 4], best[l, 5], best[l, 6], best[l, 7] < 0.01 ? "0" : sprintf("%.1f x", best[l, 7])
            if (sizes != "" && (getline size < sizes) > 0)
                printf " %.1f KB |", size / 1000
            print ""
        }
        printf "\n| Library, read 100 KB | %s |\n|---|---:|---:|---:|\n", contents
        for (l = 0; l < count; l++)
            printf "| %s | %d | %d | %d |\n", name[l], best[l, 8], best[l, 9], best[l, 10]
        print ""
    }' "$Directory/results.txt"

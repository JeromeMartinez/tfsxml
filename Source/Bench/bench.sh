#!/bin/sh
# Speed (GB per second) and memory of each library, as a table in Markdown format
# Usage: bench.sh <directory of the programs> <count of libraries> <name of the content with values> <name of the content with small items> <file with the sizes of the code or empty> <options, objects and libraries...>
#        HUGE=1 in the environment: also with 1 GB (12 GB of memory needed by some libraries, "-" if there is not enough memory)
#        RUN in the environment: command running the programs, e.g. node with WebAssembly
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
        Result=$($RUN "$Directory/bench$Index" $Keep)
        printf '%s\t%s\n' "$Index" "$Result" >> "$Directory/results.txt"
        Index=$((Index + 1))
    done
done

# Memory with long texts then values, see the list of contents in common.h
: > "$Directory/memory.txt"
Index=0
while [ $Index -lt "$Count" ]; do
    Texts=$($RUN "$Directory/bench$Index" memory 0)
    Result=$($RUN "$Directory/bench$Index" memory 1)
    printf '%s\t%s\n' "$Texts" "$Result" >> "$Directory/memory.txt"
    Index=$((Index + 1))
done

: > "$Directory/huge.txt"
if [ "$HUGE" = 1 ]; then
    for Round in 1 2; do
        Index=0
        while [ $Index -lt "$Count" ]; do
            Result=$($RUN "$Directory/bench$Index" huge) || Result=0
            printf '%s\t%s\n' "$Index" "$Result" >> "$Directory/huge.txt"
            Index=$((Index + 1))
        done
    done
fi

awk -F '\t' -v count="$Count" -v values="$Values" -v small="$Small" -v sizes="$Sizes" -v memory="$Directory/memory.txt" -v huge="$HUGE" -v huge_file="$Directory/huge.txt" '
    function times(value) { return value < 0.01 ? "0" : value < 0.05 ? "< 0.1 x" : sprintf("%.1f x", value) }
    { name[$1] = $2; for (i = 3; i <= NF; i++) if ($i + 0 > best[$1, i]) best[$1, i] = $i + 0 }
    END {
        while (huge == 1 && (getline line < huge_file) > 0) {
            split(line, used, "\t")
            if (used[2] + 0 > best[used[1], "huge"])
                best[used[1], "huge"] = used[2] + 0
        }
        printf "| Library | Mixed, 1 KB | Mixed, 100 KB | Mixed, 10 MB |%s Long texts | %s | %s | Find | Memory, long texts | Memory, %s |%s\n", huge == 1 ? " Mixed, 1 GB |" : "", values, small, tolower(values), sizes == "" ? "" : " Extra size |"
        printf "|---|%s---:|---:|---:|---:|---:|---:|---:|---:|---:|%s\n", huge == 1 ? "---:|" : "", sizes == "" ? "" : "---:|"
        for (l = 0; l < count; l++) {
            getline memories[l] < memory
            if (sizes != "")
                getline code[l] < sizes
        }
        # This library first (its name is in bold): C, C++, layer. Then the fastest ones with the mixed content of 100 KB
        for (l = 0; l < count; l++)
            rank[l] = name[l] ~ /^[*][*]/ ? 1000000 - l : best[l, 4]
        for (n = 0; n < count; n++) {
            l = -1
            for (i = 0; i < count; i++)
                if (!(i in done) && (l < 0 || rank[i] > rank[l]))
                    l = i
            done[l] = 1
            printf "| %s |", name[l]
            for (i = 3; i <= 9; i++) {
                printf " %.2f |", best[l, i] / 1000
                if (i == 5 && huge == 1)
                    printf best[l, "huge"] ? " %.2f |" : " - |", best[l, "huge"] / 1000
            }
            split(memories[l], used, "\t")
            printf " %s | %s |", times(used[1] + 0), times(used[2] + 0)
            if (sizes != "")
                printf " %.1f KB |", code[l] / 1000
            print ""
        }
        print ""
    }' "$Directory/results.txt"

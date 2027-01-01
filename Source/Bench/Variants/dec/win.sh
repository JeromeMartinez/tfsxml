cd "$(dirname "$0")"
for f in "json tfsjson_decode_blocks" "jsono tfsjson_decode_avx2" "jsono tfsjson_decode_direct" "xml tfsxml_decode_blocks"; do set -- $f; awk -v F="$2" '{l=$0; sub(/\r$/,"",l)} l ~ ("^" F "[ \t]+PROC") || l ~ ("^\\|?" F "\\|?[ \t]+PROC"){p=1} p{print "ASM " l} l ~ (F "\\|?[ \t]+ENDP"){p=0}' p/$1.asm | sed "s/^/$1 /"; done

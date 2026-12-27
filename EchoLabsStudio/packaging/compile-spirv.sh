#!/usr/bin/env bash
# Cross build only. ggml generates a 120+ MiB C++ initializer for mul_mm.
# Stream its uint64_t lengths and byte arrays directly to the MinGW assembler.
# Reject different generator output. Fall back to the compiler for ordinary files.
set -euo pipefail
compiler=$1; shift
args=("$@")
source_file=
object=
dep=
for ((i=0;i<$#;++i)); do
    case "${args[i]}" in
        -o) object=${args[i+1]} ;;
        -MF) dep=${args[i+1]} ;;
        */mul_mm.comp.cpp) source_file=${args[i]} ;;
    esac
done
if [[ -z "$source_file" || -z "$object" ]]; then exec "$compiler" "$@"; fi
export LC_ALL=C
awk '
BEGIN {print ".section .rdata,\"dr\""}
/^#include "ggml-vulkan-shaders.hpp"$/ || /^$/ {next}
/^const uint64_t [[:alnum:]_]+_len = [0-9]+;$/ {
    if (active || expected) exit 11
    expected=$5+0
    print ".balign 8\n.globl "$3"\n"$3":\n.quad "expected
    next
}
/^const unsigned char [[:alnum:]_]+_data\[[0-9]+\] = \{$/ {
    if (active || expected<1) exit 12
    split($4,a,/\[/)
    name=a[1]
    if (a[2]+0!=expected) exit 13
    print ".balign 32\n.globl "name"\n"name":"
    active=1
    next
}
/^0x/ {
    if (!active || $0 !~ /^(0x[0-9a-f][0-9a-f]?,)+$/) exit 14
    sub(/,$/,"")
    print ".byte "$0
    next
}
/^};$/ {
    if (!active) exit 15
    print ".if (.-"name")!="expected"\n.error \"Unexpected SPIR-V size\"\n.endif"
    active=expected=0; count++
    next
}
{exit 16}
END {if (!count || active || expected) exit 17}
' "$source_file" | "$compiler" -x assembler -c - -o "$object"
if [[ -n "$dep" ]]; then
    printf '%s: %s\n' "${object// /\\ }" "${source_file// /\\ }" > "$dep"
fi

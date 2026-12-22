#!/usr/bin/env bash
# Prepare the local application update. No third-party runtime, media or weights.
set -eu
src="${ECHO_SRC:-$(cd "$(dirname "$0")/.." && pwd)}"
out="${ECHO_BUILD:-$PWD/build}"
dest="${1:-$out/update/Echo Labs Studio 0.9.3}"
exe="$out/win/Echo Labs Studio.exe"
test -s "$exe"
if test -e "$dest"; then
    echo "Choose a new destination for the update." >&2
    exit 2
fi
mkdir -p "$dest/licenses"
cp "$exe" "$dest/"
for f in Prepare.cmd runtime.txt; do
    awk '{sub(/\r$/,"");printf "%s\r\n",$0}' "$src/packaging/$f" > "$dest/$f"
done
cp "$src"/licenses/*.txt "$dest/licenses/"
cp "$src/README.txt" "$dest/"
echo "Update for an existing 0.9.2 runtime staged in $dest"

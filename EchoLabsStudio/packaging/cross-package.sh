#!/usr/bin/env bash
# Stage a freshly rebuilt editor and GPU worker beside the verified runtime.
# The accepted-runtime SHA-256 manifest deliberately remains from 0.9.4.
# Usage: cross-package.sh /path/reference-runtime /path/new-folder /path/new-editor /path/new-worker
set -euo pipefail
src="$(cd "$(dirname "$0")/.." && pwd)"
if [ "$#" -ne 4 ]; then echo "Usage: $0 reference-runtime new-destination new-editor.exe new-worker.exe" >&2; exit 2; fi
reference="$(realpath "$1")"; dest="$(realpath -m "$2")"; editor="$(realpath "$3")"; worker="$(realpath "$4")"
test ! -e "$dest"; test -s "$editor"; test -s "$worker"
# Runtime list is source-controlled; verify all expected dependencies before staging.
while IFS= read -r f; do
  f="${f%$'\r'}"; [ -n "$f" ] || continue
  case "$f" in 'EchoSpeech.exe'|'Echo Labs Studio.exe') continue;; esac
  test -f "$reference/$f"
  expected="$(awk -v file="$f" 'substr($0,67)==file {print substr($0,1,64);exit}' "$src/packaging/accepted-runtime.sha256")"
  test -n "$expected"; actual="$(sha256sum "$reference/$f" | cut -d' ' -f1)"; test "$actual" = "$expected" || { echo "Dependency mismatch: $f" >&2; exit 2; }
done < "$src/packaging/runtime.txt"
mkdir -p "$dest"
while IFS= read -r f; do
  f="${f%$'\r'}"; [ -n "$f" ] || continue
  case "$f" in 'EchoSpeech.exe'|'Echo Labs Studio.exe') continue;; esac
  mkdir -p "$(dirname "$dest/$f")"; cp -- "$reference/$f" "$dest/$f"
done < "$src/packaging/runtime.txt"
cp -- "$editor" "$dest/Echo Labs Studio.exe"; cp -- "$worker" "$dest/EchoSpeech.exe"
cp -- "$src/README.txt" "$src/packaging/build-version.txt" "$src/packaging/runtime.txt" "$dest/"
cp -r -- "$src/licenses" "$dest/"
echo "Rebuilt portable folder staged: $dest"

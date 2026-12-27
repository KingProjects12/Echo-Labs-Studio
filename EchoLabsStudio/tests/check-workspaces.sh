#!/usr/bin/env bash
# Real QML workspace/action smoke test. Requires the built Studio and Python 3.
# Runtime Qt settings/model paths may be provided by the caller as usual.
set -euo pipefail
binary=$(realpath "$1")
output=${2:-$(mktemp -d)}
mkdir -p "$output"
output=$(realpath "$output")
export HOME="$output/home" XDG_CONFIG_HOME="$output/config" XDG_DATA_HOME="$output/data"
export XDG_CACHE_HOME="$output/cache" XDG_RUNTIME_DIR="$output/run"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
export QT_QPA_PLATFORM=${QT_QPA_PLATFORM:-offscreen}
export QT_QUICK_BACKEND=${QT_QUICK_BACKEND:-software}
export CLS_RENDER=cpu CLS_ASR=cpu CLS_ENCODER=cpu
python3 - "$output/source.wav" <<'PY'
import math, struct, sys, wave
# Synthetic 2-second nonmusical audio fixture, no external track or model.
with wave.open(sys.argv[1], 'wb') as f:
    f.setparams((1, 2, 16000, 0, 'NONE', 'not compressed'))
    f.writeframes(b''.join(struct.pack('<h', int(1800 * math.sin(i * 2 * math.pi * 193 / 16000))) for i in range(32000)))
PY
"$binary" --qa "$output/empty" --workspace-check
"$binary" --qa "$output/restarted" --expect-workspace signal
"$binary" --qa "$output/loaded" --input "$output/source.wav" --workspace-check
"$binary" --qa "$output/compact" --workspace-check --width 710 --height 535
cat "$output/empty/check.log" "$output/restarted/check.log" "$output/loaded/check.log" "$output/compact/check.log"

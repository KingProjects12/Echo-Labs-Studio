#!/usr/bin/env bash
# A saved full-length test project from tests/check-looks.sh with timed lines.
set -eu
testProject=$(realpath "${1:?Path to the full test project}")
app=$(realpath "${2:-out/linux/Echo Labs Studio}")
dest=$(realpath -m "${3:-qa/looks}")
test -s "$testProject" && test -x "$app"
export QT_QPA_PLATFORM=offscreen CLS_ENCODER=cpu CLS_RENDER=cpu
export HOME="$dest/profile" XDG_CONFIG_HOME="$dest/profile/config" XDG_CACHE_HOME="$dest/profile/cache" XDG_DATA_HOME="$dest/profile/data"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_DATA_HOME"
for variant in terminal:coal highlight:violet timeline:graphite orbit:lagoon stack:rose pulse:ember split:blood ribbon:lime echo:cobalt meter:wine;do
    mode=${variant%:*};color=${variant#*:}
    if [ -e "$dest/$mode" ];then echo "Output exists: $dest/$mode" >&2;exit 2;fi
    "$app" --qa "$dest/$mode" --input "$testProject" --start 3.2 --length 1.5 --sample 0.8 \
        --template "$mode" --palette "$color" --roundtrip
done
node tests/verify-templates.mjs "$dest"

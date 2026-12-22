#!/usr/bin/env bash
# Run in the source root, after tests/known-track.sh has created qa/fixture.
set -eu
root=$(realpath "${1:-qa}")
app=$(realpath "${2:-out/linux/Echo Labs Studio}")
export QT_QPA_PLATFORM=offscreen CLS_ENCODER=cpu CLS_RENDER=cpu
export HOME="$root/profile" XDG_CONFIG_HOME="$root/profile/config" XDG_CACHE_HOME="$root/profile/cache" XDG_DATA_HOME="$root/profile/data"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_DATA_HOME"
track="$root/fixture/test.mp3"
test -s "$track"
test -s "$CLS_MODEL"
qa(){
    local caseid="$1";shift
    if [ -e "$root/$caseid" ];then echo "Output directory exists: $root/$caseid" >&2;return 2;fi
    "$app" --qa "$root/$caseid" "$@"
}
qa full --input "$track" --expect-coal --language en
sample="$root/full/auto.studio"
legacy="$root/full/legacy.clsproj"
# A schema-1 document with no appearance keys and a known first-line time.
node - "$sample" "$legacy" <<'NODE'
const fs=require('node:fs')
const p=JSON.parse(fs.readFileSync(process.argv[2],'utf8'))
delete p.scene.palette;delete p.scene.template;p.scene.style='blood'
p.lines.unshift({text:'A signal',beginMs:480,endMs:1750,source:'manual',review:false,locked:false,
    words:[{text:'A',beginMs:480,endMs:700,confidence:1,estimated:false},
           {text:'signal',beginMs:700,endMs:1750,confidence:1,estimated:false}]})
fs.writeFileSync(process.argv[3],JSON.stringify(p))
NODE
qa last-red --input "$legacy" --legacy --save-only
qa trim --input "$legacy" --legacy --menu-check --range-check --template split --palette cobalt --roundtrip --save-only
qa short --input "$sample" --template terminal --palette coal --start 2 --length 9.6 --sample 2.3 --gain 0 --monitor-volume 80 --roundtrip
qa minus3 --input "$sample" --template terminal --palette coal --start 2 --length 9.6 --sample 2.3 --gain -3 --monitor-volume 20 --roundtrip
qa highlight --input "$sample" --template highlight --palette violet --start 2 --length 9.6 --sample 2.3 --roundtrip
qa timeline --input "$sample" --template timeline --palette graphite --start 2 --length 9.6 --sample 2.3 --roundtrip
qa revised --input "$legacy" --template timeline --palette wine --gain -3 --monitor-volume 75 --edit-project
qa fragment --input "$track" --language en --start 26.5 --length 9.6 --template timeline --palette violet
for mode in terminal highlight timeline;do
    for palette in coal graphite wine violet blood;do
        case "$mode-$palette" in terminal-coal|highlight-violet|timeline-graphite)continue;;esac
        qa "$mode-$palette" --input "$sample" --template "$mode" --palette "$palette" --start 3.3 --length 2.2 --sample 1 --roundtrip
    done
done
node tests/verify-track.mjs "$root"
node tests/verify-looks.mjs "$root"
bash tests/check-templates.sh "$sample" "$app" "$root/looks"

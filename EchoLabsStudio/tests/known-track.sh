#!/usr/bin/env bash
# A wholly synthetic singing-like timing fixture: independent English phrases
# above a repeating instrumental. Run from the source root with an empty destination.
set -eu
dest="${1:?supply an output directory}"
mkdir -p "$dest"
c++ -std=c++20 -O2 tests/Signal.cpp -o "$dest/score"
"$dest/score" "$dest/bed.raw"
cd "$dest"
voice(){
    local index=$1 phrase=$2
    ffmpeg -nostdin -y -loglevel error -f lavfi -i "flite=voice=slt:text='$phrase'" \
        -af 'silenceremove=start_periods=1:start_duration=0.018:start_threshold=-45dB,asetrate=16000,aresample=48000,atempo=0.93,highpass=f=90' \
        -ac 1 -c:a pcm_s16le "voice$index.wav"
}
voice 1 'The lights are shining in the city.'
voice 2 'We can hear the falling rain.'
voice 3 'Wait for the morning train.'
voice 4 'Now we are ready to go home.'
ffmpeg -nostdin -loglevel error -y -stream_loop 1 -f s16le -ar 48000 -ac 2 -i bed.raw \
    -i voice1.wav -i voice2.wav -i voice3.wav -i voice4.wav \
    -filter_complex '[0:a]volume=0.28[bed];[1:a]adelay=3450:all=1[v1];[2:a]adelay=8200:all=1[v2];[3:a]adelay=27800:all=1[v3];[4:a]adelay=32700:all=1[v4];[v1][v2][v3][v4]amix=inputs=4:normalize=0,volume=2.2[voice];[bed][voice]amix=inputs=2:duration=first:normalize=0,alimiter=limit=0.96:latency=1' \
    -t 36.7 -ar 48000 -ac 2 -c:a libmp3lame -b:a 192k -metadata title="Morning Train" -metadata artist="Echo Labs Studio" "test.mp3"
for track in voice?.wav test.mp3;do printf "%s " "$track"; ffprobe -v error -show_entries format=duration -of csv=p=0 "$track";done

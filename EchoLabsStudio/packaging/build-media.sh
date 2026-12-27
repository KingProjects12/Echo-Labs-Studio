#!/usr/bin/env bash
# Run on Linux with POSIX MinGW-w64, GNU make, nasm and pkg-config.
# Input: the three unmodified upstream tarballs in archives/; output: out/.
set -euo pipefail
cd "${1:-.}"
base=$PWD
jobs=${JOBS:-4}
export LC_ALL=C SOURCE_DATE_EPOCH=1798156800
export PKG_CONFIG_LIBDIR="$base/prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH
(cd archives; sha256sum -c - <<'HASHES'
d1406dea139dba8b99409d78222272fe25fe30cc5dad7e11c70874f45e4ed17f  ffmpeg_7.1.6.orig.tar.xz
0ca1a0c85b149646fa6ce4d600584507fdccf5a23d58e668d8701e89cee0c3fb  nv-codec-headers_12.1.14.0.orig.tar.xz
41606cb8e788a7f8c4514290646d4ba5c7bc68d9e1ccd1a73f446a90546913eb  x264_0.164.3108+git31e19f9.orig.tar.gz
HASHES
)
mkdir -p out prefix
for lib in x264 nv-codec-headers ffmpeg; do
  mkdir -p "$lib"
  tar xf archives/"${lib}"_*.orig.tar.* --strip-components=1 -C "$lib"
done
make -C nv-codec-headers PREFIX="$base/prefix" install
cross=x86_64-w64-mingw32-
(
  cd x264
  ./configure --host=x86_64-w64-mingw32 --cross-prefix=$cross --prefix="$base/prefix" \
    --enable-static --disable-cli --disable-opencl --disable-avs --disable-lavf \
    --disable-ffms --disable-gpac --disable-lsmash --bit-depth=8 --chroma-format=420 --disable-interlaced
  make -j"$jobs"
  make install
)
cd ffmpeg
./configure --arch=x86_64 --target-os=mingw32 --cross-prefix=$cross --enable-cross-compile \
  --pkg-config=pkg-config --pkg-config-flags=--static --disable-autodetect --disable-everything \
  --enable-gpl --enable-libx264 --enable-ffmpeg --enable-ffprobe --disable-doc --disable-debug \
  --disable-network --disable-ffplay --enable-static --disable-shared --enable-ffnvcodec --enable-nvenc \
  --enable-encoder=libx264,h264_nvenc,aac,pcm_s16le,wrapped_avframe \
  --enable-decoder=wrapped_avframe,rawvideo,h264,aac,mp3,mp3float,mp2,mp2float,pcm_u8,pcm_s16le,pcm_s24le,pcm_s32le,pcm_f32le,pcm_f64le,mjpeg,png,adpcm_ima_wav,adpcm_ms,pcm_alaw,pcm_mulaw \
  --enable-parser=mpegaudio,aac,h264 --enable-demuxer=mp3,wav,mov,pcm_s16le,rawvideo \
  --enable-muxer=mp4,mov,pcm_s16le,null --enable-protocol=file,pipe --enable-indev=lavfi \
  --enable-filter=color,scale,format,aformat,setparams,aresample,volume,anull,null,atrim,trim,transpose,hflip,vflip,buffer,buffersink,abuffer,abuffersink \
  --enable-swscale --enable-swresample --extra-ldflags='-static -static-libgcc -Wl,--no-insert-timestamp'
for feature in LIBX264_ENCODER H264_NVENC_ENCODER PCM_S16LE_DEMUXER PCM_S16LE_MUXER VOLUME_FILTER LAVFI_INDEV; do
  grep -q "^#define CONFIG_${feature} 1" config_components.h || { echo "Missing $feature";exit 1; }
done
make -j"$jobs" ffmpeg.exe ffprobe.exe
cp ffmpeg.exe ffprobe.exe ../out
cp config.h config_components.h ../out

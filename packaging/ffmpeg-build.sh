#!/bin/sh
# Bazarish project (c) 2026
# Static x264 and an FFmpeg holding only what the video converter uses, for the AppImage and the musl build.
# Qt keeps its own FFmpeg for playback; this copy is linked into the program alone.
set -eu

readonly kUsage="usage: ffmpeg-build.sh <prefix> <work dir> <jobs>"
readonly kPrefix=${1:?$kUsage}
readonly kWork=${2:?$kUsage}
readonly kJobs=${3:?$kUsage}
# The head of x264's stable branch.
readonly kX264=31e19f92f00c7003fa115047ce50978bc98c3a0d
readonly kFfmpeg=7.1
readonly kMark=$kPrefix/.ffmpeg-$kFfmpeg-x264-$kX264

if [ -f "$kMark" ]; then
    echo "== ffmpeg already built"
    exit 0
fi
mkdir -p "$kWork"
cd "$kWork"

wget -q -O "x264-$kX264.tar.bz2.part" \
    "https://code.videolan.org/videolan/x264/-/archive/$kX264/x264-$kX264.tar.bz2"
mv "x264-$kX264.tar.bz2.part" "x264-$kX264.tar.bz2"
rm -rf "x264-$kX264"
tar xf "x264-$kX264.tar.bz2"
cd "x264-$kX264"
./configure --prefix="$kPrefix" --enable-static --enable-pic --disable-cli
make -j"$kJobs"
make install
cd "$kWork"
rm -rf "x264-$kX264" "x264-$kX264.tar.bz2"

wget -q -O "ffmpeg-$kFfmpeg.tar.xz.part" "https://ffmpeg.org/releases/ffmpeg-$kFfmpeg.tar.xz"
mv "ffmpeg-$kFfmpeg.tar.xz.part" "ffmpeg-$kFfmpeg.tar.xz"
rm -rf "ffmpeg-$kFfmpeg"
tar xf "ffmpeg-$kFfmpeg.tar.xz"
cd "ffmpeg-$kFfmpeg"
PKG_CONFIG_PATH="$kPrefix/lib/pkgconfig" ./configure --prefix="$kPrefix" \
    --enable-gpl --enable-libx264 --pkg-config-flags=--static \
    --enable-static --disable-shared --enable-pic \
    --disable-programs --disable-doc --disable-network --disable-autodetect \
    --disable-avdevice --disable-avfilter --disable-everything \
    --enable-decoders --enable-demuxers --enable-parsers --enable-bsfs --enable-protocol=file \
    --enable-encoder=libx264,aac --enable-muxer=mp4
make -j"$kJobs"
make install
cd "$kWork"
rm -rf "ffmpeg-$kFfmpeg" "ffmpeg-$kFfmpeg.tar.xz"
touch "$kMark"

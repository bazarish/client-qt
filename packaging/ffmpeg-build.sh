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
readonly kFfmpegSha256=40973d44970dbc83ef302b0609f2e74982be2d85916dd2ee7472d30678a7abe6
readonly kMark=$kPrefix/.ffmpeg-$kFfmpeg-x264-$kX264

if [ -f "$kMark" ]; then
    echo "== ffmpeg already built"
    exit 0
fi
mkdir -p "$kWork"
cd "$kWork"

rm -rf "x264-$kX264"
git init -q "x264-$kX264"
cd "x264-$kX264"
git fetch -q --depth 1 https://code.videolan.org/videolan/x264.git "$kX264"
git checkout -q --detach "$kX264"
./configure --prefix="$kPrefix" --enable-static --enable-pic --disable-cli
make -j"$kJobs"
make install
cd "$kWork"
rm -rf "x264-$kX264"

wget -q -O "ffmpeg-$kFfmpeg.tar.xz" "https://ffmpeg.org/releases/ffmpeg-$kFfmpeg.tar.xz"
echo "$kFfmpegSha256  ffmpeg-$kFfmpeg.tar.xz" | sha256sum -c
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

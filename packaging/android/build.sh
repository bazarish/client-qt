#!/bin/bash
# Bazarish project (c) 2026
# The toolchain comes from the environment.
# The package comes out aligned and unsigned: the release signs it with its own key.
set -eu -o pipefail

readonly kJobs=${BAZARISH_JOBS:-4}
readonly kSdk=${ANDROID_SDK_ROOT:?the Android SDK, as ANDROID_SDK_ROOT}
readonly kNdk=${ANDROID_NDK_ROOT:?the NDK, as ANDROID_NDK_ROOT}
readonly kQt=${QT_ANDROID_ROOT:?Qt for Android of the ABI built, as QT_ANDROID_ROOT}
readonly kQtHost=${QT_HOST_ROOT:?the desktop Qt of the same version, as QT_HOST_ROOT}
readonly kBuildTools=${ANDROID_BUILD_TOOLS:?the build-tools version, as ANDROID_BUILD_TOOLS}
readonly kUsage="usage: build.sh <arm64-v8a|x86_64> <output dir>"
readonly kAbi=${1:?$kUsage}
readonly kOut=$(realpath -m "${2:?$kUsage}")
case $kAbi in
    arm64-v8a) readonly kName=arm64 ;;
    x86_64) readonly kName=x64 ;;
    *)
        echo "$kUsage" >&2
        exit 1
        ;;
esac
readonly kSource=$(cd "$(dirname "$0")/../.." && pwd)
readonly kPrefix=$kOut/prefix
readonly kBuild=$kOut/build
readonly kApk=$kOut/Bazarish-android-$kName.apk
readonly kAlignment=4

BAZARISH_JOBS=$kJobs "$kSource/packaging/android/deps.sh" "$kAbi" "$kPrefix" "$kOut/work"

"$kQt/bin/qt-cmake" -S "$kSource" -B "$kBuild" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DQT_HOST_PATH="$kQtHost" -DANDROID_SDK_ROOT="$kSdk" -DANDROID_NDK_ROOT="$kNdk" \
    -DCMAKE_FIND_ROOT_PATH="$kPrefix" -DCMAKE_PREFIX_PATH="$kPrefix" \
    -DOPENSSL_ROOT_DIR="$kPrefix" -DOPENSSL_USE_STATIC_LIBS=TRUE \
    -DSQLCIPHER_LIBRARY="$kPrefix/lib/libsqlcipher.a" -DSQLCIPHER_INCLUDE_DIR="$kPrefix/include"
cmake --build "$kBuild" --target apk -j "$kJobs"

readonly kTools=$kSdk/build-tools/$kBuildTools
"$kTools/zipalign" -p -f "$kAlignment" \
    "$kBuild/android-build/build/outputs/apk/release/android-build-release-unsigned.apk" "$kApk"
"$kTools/zipalign" -c -p "$kAlignment" "$kApk"
echo "== $kApk"

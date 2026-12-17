#!/usr/bin/env bash
# Package an Android release of Portable Ops Native: a signed APK for arm64-v8a
# phones and handhelds, or for armeabi-v7a Wear OS watches (Android 10+, Vulkan 1.1).
#
#   scripts/package-android.sh [po] [--target phone|wear] [--jobs N] [--version VERSION] [--skeleton]
#
# --target phone (default): arm64-v8a, landscape, for phones and handhelds.
# --target wear: armeabi-v7a (Wear OS watches run a 32-bit userspace), the
#   standalone watch manifest in packaging/android/wear. Both share one
#   application id and must be signed with the same key.
#
# The APK carries the port's native code (libmain.so), SDL3, FFmpeg and TinyCC
# (libtcc.so); no game code and no disc data. Players pick their own ISO in
# the in-app setup; the first start translates the game and compiles it on the
# device into a sealed cache (portablekit/docs/C_CORPUS.md). --skeleton only
# changes the file name (CI build checks).
#
# Needs ANDROID_HOME (SDK with build-tools and a platform), ANDROID_NDK (r27+),
# CMake, Ninja, Python 3, glslang, a JDK and git. The release key comes from
# KEYSTORE, KEYSTORE_PASS and KEY_ALIAS, or from the file KEY_ENV that sets
# them; without one the APK is signed with a throwaway key (build_apk.sh).
# The key is never in the repository.
#
# Output: out/release-android-<edition>/dist/<slug>-<version>-<android-arm64|wearos-armv7>.apk
# and SHA256SUMS.
set -euo pipefail

repo_dir="$(cd "$(dirname "$0")/.." && pwd)"
edition=po
jobs=2
version=""
skeleton=0
target=phone
while [[ $# -gt 0 ]]; do
    case "$1" in
        po) edition=po; shift ;;
        pop|pop-eu|pop-jp) echo "error: only po is set up for Android so far" >&2; exit 2 ;;
        --jobs) jobs="${2:?--jobs needs a value}"; shift 2 ;;
        --version) version="${2:?--version needs a value}"; shift 2 ;;
        --skeleton) skeleton=1; shift ;;
        --target) target="${2:?--target needs phone or wear}"; shift 2 ;;
        -h|--help) sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
        *) echo "unknown argument $1" >&2; exit 2 ;;
    esac
done

: "${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
: "${ANDROID_NDK:?set ANDROID_NDK to the Android NDK}"
toolchain="$ANDROID_NDK/build/cmake/android.toolchain.cmake"
[[ -f "$toolchain" ]] || { echo "error: $toolchain not found" >&2; exit 1; }

APP_ID=io.github.gusdslara.portableopsnative
slug=portable-ops-native
min_api=29
platform="android-$min_api"
SDL3_VERSION=3.4.20
SDL3_URL="https://github.com/libsdl-org/SDL/releases/download/release-$SDL3_VERSION/SDL3-$SDL3_VERSION.tar.gz"
# ZXing core draws the QR code of the watch's transfer screen.
ZXING_VERSION=3.5.3
ZXING_URL="https://repo1.maven.org/maven2/com/google/zxing/core/$ZXING_VERSION/core-$ZXING_VERSION.jar"
ZXING_SHA256=8d8064c1636fdaef7189dd9055c7d59950a8940a12f2293956446ec3c109fd82

if [[ -n "${KEY_ENV:-}" && -z "${KEYSTORE:-}" ]]; then
    set -a
    # shellcheck disable=SC1090
    source "$KEY_ENV"
    set +a
fi

if [[ -z "$version" ]]; then
    version="$(git -C "$repo_dir" describe --tags --always --dirty)"
    version="${version#v}"
fi
case "$target" in
    phone) abi=arm64-v8a; label=android-arm64; manifest=""; code_suffix=2; wear=OFF ;;
    wear) abi=armeabi-v7a; label=wearos-armv7; manifest="$repo_dir/packaging/android/wear/AndroidManifest.xml"; code_suffix=1; wear=ON
          extra_java="$repo_dir/packaging/android/wear/java" ;;
    *) echo "error: --target must be phone or wear" >&2; exit 2 ;;
esac
# Distinct version codes per target, so one id can carry both APKs.
version_code="$(( $(git -C "$repo_dir" rev-list --count HEAD) * 10 + code_suffix ))"
suffix=""
[[ "$skeleton" == 1 ]] && suffix="-skeleton"
name="$slug-$version-$label$suffix"

work="$repo_dir/out/release-android-$edition"
build_dir="$work/build-$target$suffix"
deps="$work/deps"
dist="$work/dist"
mkdir -p "$deps" "$dist"
step() { printf '\n== %s\n' "$*"; }

# Bring your own ROM: a package never carries recompiled game code. The app
# translates the player's game and compiles it with TinyCC on the device
# (PORTABLEKIT_C_CORPUS), so a checkout with a corpus is refused.
for corpus in generated overlays units; do
    if [[ -n "$(ls -A "$repo_dir/profiles/$edition/$corpus" 2> /dev/null)" ]]; then
        echo "error: profiles/$edition/$corpus holds recompiled game code; package from a checkout without it" >&2
        exit 1
    fi
done

# Without the C corpus and TinyCC the app builds but can never prepare the
# player's game, so a submodule at a commit that predates them is refused.
[[ -f "$repo_dir/portablekit/third_party/tinycc/tinycc.cmake" ]] || {
    echo "error: portablekit has no TinyCC (wrong submodule commit); run: git submodule update --init" >&2
    exit 1
}

step "SDL3 $SDL3_VERSION for Android"
sdl_source="$deps/SDL3-$SDL3_VERSION"
sdl_install="$deps/sdl3-$SDL3_VERSION-$abi"
stamp="$SDL3_VERSION $abi $platform $ANDROID_NDK"
if [[ ! -f "$sdl_install/.stamp" || "$(cat "$sdl_install/.stamp")" != "$stamp" ]]; then
    rm -rf "$sdl_source" "$deps/sdl3-build-$abi" "$sdl_install"
    [[ -f "$deps/SDL3-$SDL3_VERSION.tar.gz" ]] || curl -fsSL -o "$deps/SDL3-$SDL3_VERSION.tar.gz" "$SDL3_URL"
    tar -xzf "$deps/SDL3-$SDL3_VERSION.tar.gz" -C "$deps"
    cmake -S "$sdl_source" -B "$deps/sdl3-build-$abi" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM="$platform" -DCMAKE_BUILD_TYPE=Release \
        -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
        -DCMAKE_INSTALL_PREFIX="$sdl_install" > "$deps/sdl3-configure.log"
    cmake --build "$deps/sdl3-build-$abi" -j "$jobs" > "$deps/sdl3-build-$abi.log"
    cmake --install "$deps/sdl3-build-$abi" > /dev/null
    echo "$stamp" > "$sdl_install/.stamp"
fi

extra_jars=""
if [[ -n "${extra_java:-}" ]]; then
    zxing="$deps/zxing-core-$ZXING_VERSION.jar"
    [[ -f "$zxing" ]] || curl -fsSL -o "$zxing" "$ZXING_URL"
    echo "$ZXING_SHA256  $zxing" | sha256sum -c --quiet - || { rm -f "$zxing"; echo "error: zxing checksum" >&2; exit 1; }
    extra_jars="$zxing"
fi

step "Native code for $abi ($build_dir)"
cmake -S "$repo_dir" -B "$build_dir" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM="$platform" -DCMAKE_BUILD_TYPE=Release \
    -DMGS_EDITION="$edition" -DMGS_WEAR="$wear" -DPORTABLEKIT_ANDROID_APP=ON -DPSPRECOMP_BUILD_TESTS=OFF \
    -DPORTABLEKIT_C_CORPUS=ON -DPORTABLEKIT_C_CORPUS_COMPACT="$wear" \
    -DSDL3_DIR="$sdl_install/lib/cmake/SDL3" -DCMAKE_FIND_ROOT_PATH="$sdl_install" \
    > "$work/configure-$target$suffix.log"
cmake --build "$build_dir" -j "$jobs"

step "Packing $name.apk"
apk="$dist/$name.apk"
rm -f "$apk" "$apk.idsig"
# gl-updater (packaging/android/gl-updater, from apps-hub/tools/sync-android.sh): automatic updates
# and notices from apps.gustavolara.pro. Its manifest is laid over the app's here (no Gradle merger),
# and its Java is compiled with the app's. Published with ../apps-hub/publish.py android portable-ops.
updater="$repo_dir/packaging/android/gl-updater"
merged_manifest="$work/AndroidManifest-$target.xml"
python3 "$repo_dir/scripts/android-updater-manifest.py" \
    "${manifest:-$repo_dir/portablekit/packaging/android/AndroidManifest.xml}" \
    "$updater/src/main/AndroidManifest.xml" "$APP_ID" portable-ops "$merged_manifest"
ABI="$abi" MANIFEST="$merged_manifest" EXTRA_JAVA="$updater/src/main/java ${extra_java:-}" EXTRA_JARS="$extra_jars" APP_ID="$APP_ID" GAME_RES="$repo_dir/packaging/android/res" GAME_REPO="$repo_dir" \
    NOTICES="$repo_dir/packaging/THIRD_PARTY_NOTICES.md" \
    VERSION_NAME="$version" VERSION_CODE="$version_code" ANDROID_NDK="$ANDROID_NDK" \
    bash "$repo_dir/portablekit/packaging/android/build_apk.sh" \
    "$build_dir" "$sdl_source" "$sdl_install/lib/libSDL3.so" "$apk"
rm -f "$apk.idsig"

step "Checking the APK"
build_tools="$(ls -d "$ANDROID_HOME"/build-tools/* | sort -V | tail -1)"
"$build_tools/apksigner" verify --print-certs "$apk" > "$work/verify-$target.txt" 2>&1 ||
    { cat "$work/verify-$target.txt"; echo "error: apksigner verify failed" >&2; exit 1; }
grep -E "Signer #1 certificate (DN|SHA-256)" "$work/verify-$target.txt" || cat "$work/verify-$target.txt"
unzip -l "$apk" "lib/$abi/libtcc.so" > /dev/null || { echo "error: the APK has no libtcc.so" >&2; exit 1; }
"$repo_dir/scripts/check-no-game-data.sh" "$apk" || { echo "error: the APK holds game data or code" >&2; exit 1; }
"$build_tools/aapt2" dump badging "$apk" | grep -E "^package:|^minSdkVersion|^application-label:|^native-code" || true
(cd "$dist" && sha256sum ./*.apk | sed 's#  \./#  #' > SHA256SUMS)
echo
echo "$apk ($(du -h "$apk" | cut -f1))"

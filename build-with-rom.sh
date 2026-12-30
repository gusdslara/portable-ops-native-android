#!/usr/bin/env bash
# Build your own copy of the app with your game's code already compiled.
#
#   ./build-with-rom.sh [--target phone|watch|all] [--abi arm64-v8a|armeabi-v7a|all]
#                       [--rom FILE] [--signing FILE] [--jobs N] [--module-opt LEVEL]
#                       [--install SERIAL]
#
# Put your Portable Ops (USA, ULUS-10202) .iso in this folder. This computer
# recompiles the game's executable and the code of every stage, compiles it with
# the NDK's Clang for each ABI and packs it into
# personal/portable-ops-native-<version>-<phone|watch>[-<abi>]-personal.apk. The
# app then skips "Preparing the game" and the pause at each level's first load.
# The ISO itself is not in the APK: give it to the app as usual.
#
#   --target      which app to build (default: all)
#   --abi         which ABI goes in the APK (default: all, one APK with both).
#                 Choose your device's: the code is large and takes hours per ABI
#   --rom         an ISO elsewhere
#   --signing     a file that sets KEYSTORE, KEYSTORE_PASS and KEY_ALIAS, or a
#                 release.properties (storeFile, storePassword, keyAlias); without
#                 it the APK gets this computer's Android debug key
#   --jobs        parallel compiles (default: half the cores, one per 2 GB of RAM)
#   --module-opt  optimization of the stage code: 0, 1, 2, 3 or s (default 1:
#                 as fast as 2 in our measurements, and compiles in a third of the
#                 time). The game's main code is always -O2
#   --install     install on that adb serial at the end (adb -s SERIAL install -r)
#
# FOR YOUR OWN USE: the APK holds code from your disc. Never publish it.
set -euo pipefail

root="$(cd "$(dirname "$0")" && pwd)"
target=all abi=all rom="" signing="" serial="" jobs="" module_opt=1
die() { echo "error: $*" >&2; exit 1; }
while [[ $# -gt 0 ]]; do
    case "$1" in
        --target|--abi|--rom|--signing|--jobs|--module-opt|--install) [[ $# -ge 2 ]] || die "$1 needs a value" ;;&
        --target) target="$2"; shift 2 ;;
        --abi) abi="$2"; shift 2 ;;
        --rom) rom="$(realpath -m "$2")"; shift 2 ;;
        --signing) signing="$(realpath -m "$2")"; shift 2 ;;
        --jobs) jobs="$2"; shift 2 ;;
        --module-opt) module_opt="$2"; shift 2 ;;
        --install) serial="$2"; shift 2 ;;
        -h|--help) sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown argument $1 (see --help)" ;;
    esac
done
case "$target" in phone|watch) targets=("$target") ;; all) targets=(phone watch) ;; *) die "--target must be phone, watch or all" ;; esac
case "$abi" in arm64-v8a|armeabi-v7a|all) ;; *) die "--abi must be arm64-v8a, armeabi-v7a or all" ;; esac
[[ "$module_opt" =~ ^[0-3s]$ ]] || die "--module-opt must be 0, 1, 2, 3 or s"
[[ -z "$signing" || -f "$signing" ]] || die "--signing: $signing not found"
[[ -z "$jobs" || "$jobs" =~ ^[1-9][0-9]*$ ]] || die "--jobs must be a number"
if [[ -z "$jobs" ]]; then
    jobs=$(( $(nproc) / 2 ))
    memory=$(( $(awk '/^MemTotal/ { print $2 }' /proc/meminfo) / 2097152 ))
    (( jobs <= memory )) || jobs=$memory
    (( jobs > 0 )) || jobs=1
fi

# Everything the build needs, all at once.
sdk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
if [[ -z "$sdk" && -d "$HOME/Android/Sdk" ]]; then sdk="$HOME/Android/Sdk"; fi
# The SDK's own CMake and Ninja serve when the system has none.
if [[ -n "$sdk" ]]; then
    for tools in "$sdk"/cmake/*/bin; do [[ -d "$tools" ]] && PATH="$PATH:$tools"; done
    PATH="$PATH:$sdk/platform-tools"
fi
[[ -z "${JAVA_HOME:-}" ]] || PATH="$JAVA_HOME/bin:$PATH"
export PATH
missing=()
need() { missing+=("$1"); }
for tool in python3 git curl unzip zip make cmake ninja; do command -v "$tool" > /dev/null || need "$tool"; done
command -v c++ > /dev/null || need "a C++20 compiler for this computer (g++ or clang++)"
command -v glslangValidator > /dev/null || command -v glslang > /dev/null || need "glslang (glslang-tools)"
java_version="$(javac -version 2>&1 | sed -n 's/^javac \([0-9]*\).*/\1/p' || true)"
[[ "$java_version" =~ ^[0-9]+$ && "$java_version" -ge 17 ]] || need "a JDK 17 or newer (set JAVA_HOME)"
ndk="${ANDROID_NDK:-}"
if [[ -z "$sdk" || ! -d "$sdk" ]]; then
    need "the Android SDK (set ANDROID_HOME)"
else
    compgen -G "$sdk/build-tools/*/apksigner" > /dev/null || need "build tools: sdkmanager 'build-tools;35.0.0'"
    compgen -G "$sdk/platforms/android-*/android.jar" > /dev/null || need "a platform: sdkmanager 'platforms;android-35'"
    [[ -n "$ndk" ]] || ndk="$sdk/ndk/28.2.13676358"
fi
[[ -f "$ndk/build/cmake/android.toolchain.cmake" ]] || need "the NDK: sdkmanager 'ndk;28.2.13676358' (or set ANDROID_NDK)"
[[ -f "$root/portablekit/third_party/tinycc/tinycc.cmake" ]] || need "the submodule: git submodule update --init --recursive"
[[ -z "$serial" ]] || command -v adb > /dev/null || need "adb: sdkmanager 'platform-tools'"
if [[ ${#missing[@]} -gt 0 ]]; then
    echo "error: this computer is missing:" >&2
    printf '  - %s\n' "${missing[@]}" >&2
    exit 1
fi
export ANDROID_HOME="$sdk" ANDROID_NDK="$ndk"

step() { printf '\n== %s\n' "$*"; }
quiet() { # LOG COMMAND...: the output only when it fails
    local log="$1"; shift
    "$@" > "$log" 2>&1 || { tail -40 "$log" >&2; die "failed; full output in $log"; }
}
work="$root/out/rom"
profile="$root/profiles/po"
mkdir -p "$work"

step "Checking your disc"
rom_args=(--executable "$work/EBOOT.elf")
[[ -z "$rom" ]] || rom_args+=("$rom")
iso="$(python3 "$root/scripts/find_rom.py" "${rom_args[@]}")"
echo "$iso"

step "Building the recompiler"
quiet "$work/host-configure.log" cmake -S "$root/portablekit" -B "$work/host" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPSPRECOMP_BUILD_TESTS=OFF
quiet "$work/host-build.log" cmake --build "$work/host" -j "$jobs" --target psp_recomp
export PSP_RECOMP="$work/host/psp_recomp"

# Stage code already generated is kept, unless another recompiler wrote it.
translator="$(cat "$root"/portablekit/src/{codegen,decoder,program_analysis,elf32}.cpp "$root"/portablekit/include/psprecomp/*.hpp | sha256sum | cut -d' ' -f1)"
if [[ "$(cat "$profile/overlays/.translator" 2> /dev/null || true)" != "$translator" ]]; then
    rm -rf "$profile/overlays" "$profile/units"
fi
step "Recompiling the game (main executable)"
quiet "$work/recompile.log" "$PSP_RECOMP" "$work/EBOOT.elf" --auto "$profile/generated"
step "Recompiling the stages"
rm -rf "$work/stages"
quiet "$work/stage-images.log" python3 "$root/scripts/stage-images.py" po "$iso" "$work/stages"
mkdir -p "$profile/overlays"
quiet "$work/stages.log" python3 "$root/scripts/add-modules.py" po "$work/stages"
echo "$translator" > "$profile/overlays/.translator"
rm -rf "$work/stages" "$work/EBOOT.elf"
echo "$(find "$profile/generated" "$profile/units" "$profile/overlays" -name '*.cpp' | wc -l) C++ files"

if [[ -n "$signing" ]]; then
    if grep -q '^storeFile' "$signing"; then # Gradle's release.properties
        property() { sed -n "s/^$1[ ]*=[ ]*//p" "$signing" | tail -1; }
        KEYSTORE="$(property storeFile)" KEYSTORE_PASS="$(property storePassword)" KEY_ALIAS="$(property keyAlias)"
    else
        # shellcheck disable=SC1090
        source "$signing"
    fi
    export KEYSTORE KEYSTORE_PASS KEY_ALIAS
else
    # One key for every build, so that a later one installs over this one.
    export KEYSTORE="$HOME/.android/debug.keystore" KEYSTORE_PASS=android KEY_ALIAS=androiddebugkey
    if [[ ! -f "$KEYSTORE" ]]; then
        mkdir -p "$HOME/.android"
        keytool -genkeypair -keystore "$KEYSTORE" -storepass android -keypass android -alias androiddebugkey \
            -keyalg RSA -keysize 2048 -validity 10950 -dname "CN=Android Debug,O=Android,C=US" 2> /dev/null
    fi
fi
version="$(sed -n 's/^## \([0-9][0-9.]*\) .*/\1/p' "$root/CHANGELOG.md" | head -1)"
declare -A package_target=([phone]=phone [watch]=wear)
built=()
for t in "${targets[@]}"; do
    step "Compiling the $t app ($abi; this takes hours, and resumes if interrupted)"
    quiet "$work/package-$t.log" "$root/scripts/package-android.sh" po --personal --target "${package_target[$t]}" \
        --abi "$abi" --version "$version" --jobs "$jobs" --module-opt "$module_opt"
    apk="$root/personal/portable-ops-native-$version-$t$([[ "$abi" == all ]] || echo "-$abi")-personal.apk"
    [[ -f "$apk" ]] || die "$apk was not written; see $work/package-$t.log"
    echo "$apk ($(du -h "$apk" | cut -f1))"
    built+=("$apk")
done

if [[ -n "$serial" ]]; then
    step "Installing on $serial"
    kind=phone
    [[ "$(adb -s "$serial" shell getprop ro.build.characteristics)" == *watch* ]] && kind=watch
    apk=""
    for candidate in "${built[@]}"; do [[ "$(basename "$candidate")" == *"-$kind-"* ]] && apk="$candidate"; done
    [[ -n "$apk" ]] || die "$serial is a $kind and no $kind app was built (use --target $kind)"
    adb -s "$serial" install -r "$apk" ||
        die "not installed. If it says INSTALL_FAILED_UPDATE_INCOMPATIBLE, the installed app has another signature: uninstall it first (that deletes its saves) or pass --signing"
fi
echo
echo "For your own use only: these APKs hold code from your disc. Do not publish them."

#!/usr/bin/env bash
# Refuses a package that carries anything of the game: disc images, files
# from a disc, or recompiled game code. Bring your own ROM: the player's ISO
# is translated and compiled on their own device.
#
#   scripts/check-no-game-data.sh PACKAGE [PACKAGE...]   (.apk, .zip, .tar.gz, folder)
set -euo pipefail

[[ $# -gt 0 ]] || { echo "usage: $0 PACKAGE [PACKAGE...]" >&2; exit 2; }
status=0
for package in "$@"; do
    work="$(mktemp -d)"
    trap 'rm -rf "$work"' EXIT
    case "$package" in
        *.apk|*.zip) unzip -qq -o "$package" -d "$work" ;;
        *.tar.gz|*.tgz) tar -xzf "$package" -C "$work" ;;
        *) [[ -d "$package" ]] || { echo "$package: not a package" >&2; exit 2; }; cp -a "$package/." "$work/" ;;
    esac
    problems=()
    # Disc images and files only a disc has.
    while IFS= read -r file; do problems+=("disc data: ${file#"$work"/}"); done < <(
        find "$work" -type f \( -iname '*.iso' -o -iname '*.cso' -o -iname '*.pbp' -o -iname '*.prx' -o -iname 'EBOOT.*' \
            -o -iname 'PARAM.SFO' -o -iname 'DATA.BIN' -o -iname '_zar' -o -iname '*.elf' \))
    # The owner's own build (./build-with-rom.sh), whatever else it holds.
    while IFS= read -r file; do problems+=("personal build: ${file#"$work"/}"); done < <(
        find "$work" -type f -name 'PERSONAL_BUILD.txt')
    # Recompiled code: corpus libraries, or a library with generated functions.
    while IFS= read -r file; do problems+=("recompiled module library: ${file#"$work"/}"); done < <(
        find "$work" -type f -name 'libovl*.so')
    while IFS= read -r file; do
        # grep reads to the end: with -q it stops at the first match, strings
        # dies on the closed pipe and pipefail turns the match into a miss.
        if [[ "$(strings -n 12 "$file" | grep -cE 'recomp_unit_[0-9]{4}|register_recomp_unit_|_mgp_stage_[0-9A-F]{16}_registry' || true)" != 0 ]]; then
            problems+=("recompiled game code in ${file#"$work"/}")
        fi
    done < <(find "$work" -type f \( -name '*.so' -o -name '*.dll' -o -name '*.exe' -o -perm -u+x \))
    if [[ ${#problems[@]} -gt 0 ]]; then
        echo "FAIL $package"
        printf '  %s\n' "${problems[@]}"
        status=1
    else
        echo "ok   $package"
    fi
    rm -rf "$work"
    trap - EXIT
done
exit $status

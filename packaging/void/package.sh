#!/usr/bin/env bash
# Build the native JES CMake payload and package it for x86_64 glibc Void.
# Run this on Void or inside the official Void glibc container.
set -euo pipefail
export LC_ALL=C

[[ $# == 1 && "$1" == /* ]] || { echo "Usage: $0 /absolute/artifact/directory" >&2; exit 2; }
out=$1
release=${JES_PACKAGE_VERSION:-0.1.0}
revision=${JES_PACKAGE_REVISION:-1}
[[ "$release" =~ ^[0-9]+([.][0-9]+)+$ && "$revision" =~ ^[1-9][0-9]*$ ]] ||
    { echo "Invalid JES_PACKAGE_VERSION or JES_PACKAGE_REVISION" >&2; exit 2; }
[[ "$(xbps-uhelper arch)" == x86_64 ]] ||
    { echo "This builder supports Void x86_64 glibc only" >&2; exit 2; }
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# Void's default GCC 14 does not support CMake's CXX26 requirement.
export CC=${CC:-clang}
export CXX=${CXX:-clang++}
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-2}
vw_prefix=$("$repo/packaging/common/bootstrap-vw.sh" "$tmp/vw")
CMAKE_PREFIX_PATH="$vw_prefix${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}" \
    "$repo/packaging/common/build-vw.sh" configure "$tmp/build" -DJES_BUNDLE_VW_SHADERC=ON
"$repo/packaging/common/build-vw.sh" build "$tmp/build"
"$repo/packaging/common/build-vw.sh" install "$tmp/build" "$tmp/stage"

# Generate XBPS's regular dependencies and ABI requirements from the staged
# ELF binaries, and add external tools used by the installed shell/scripts.
# ldd is deliberately avoided so no staged binary runs during metadata scan.
shlibs=$(
    while IFS= read -r -d '' binary; do
        if readelf -h "$binary" >/dev/null 2>&1; then
            readelf -d "$binary" | sed -n 's/.*(NEEDED).*Shared library: \[\([^]]*\)\].*/\1/p'
        fi
    done < <(find "$tmp/stage/usr" -type f -perm /111 -print0)
)
[[ -n "$shlibs" ]] || { echo "No dynamic dependencies detected" >&2; exit 1; }
mapfile -t libs < <(LC_ALL=C sort -u <<< "$shlibs")
case " ${libs[*]} " in
    *" libvw"*) echo "Unexpected dependency on an unstaged VW shared library" >&2; exit 1 ;;
esac
deps=(bash cava coreutils dbus ffmpeg findutils gawk glib grep jq mesa-vulkan-lavapipe pamixer pulseaudio-utils
    python3 sed shaderc unzip wl-clipboard zip)
for soname in "${libs[@]}"; do
    # SONAME symlinks are package-owned, including glibc's actual library files.
    owner=$(xbps-query -o "/usr/lib/$soname")
    if [[ -z "$owner" || "$owner" == *$'\n'* ]]; then
        printf 'Expected one installed Void owner for %s; got: %s\n' "$soname" "$owner" >&2
        exit 1
    fi
    owner=${owner%%:*}
    name=$(xbps-uhelper getpkgname "$owner")
    xbps-query -p shlib-provides "$name" | grep -Fx "$soname" >/dev/null ||
        { printf 'XBPS provider %s does not advertise %s\n' "$owner" "$soname" >&2; exit 1; }
    deps+=("$name")
done
mapfile -t deps < <(printf '%s>=0\n' "${deps[@]}" | LC_ALL=C sort -u)

mkdir -p "$out"
(
    cd -- "$out"
    xbps-create --architecture x86_64 \
        --pkgver "jes-shell-${release}_${revision}" \
        --homepage https://github.com/ORFLEM/just_enough_shell \
        --license 'BSD-3-Clause, BSD-2-Clause, ISC, MIT, OFL-1.1' \
        --maintainer 'JES maintainers <zenkinzahar@gmail.com>' \
        --desc 'Just Enough Shell for Wayland (native VW/Facet)' \
        --dependencies "${deps[*]}" --shlib-requires "${libs[*]}" "$tmp/stage"
)

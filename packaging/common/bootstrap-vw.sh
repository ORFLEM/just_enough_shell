#!/usr/bin/env bash
# Build the exact VW/Facet SDK pinned by JES, against the target distro's libraries.
set -euo pipefail
[[ $# == 1 && "$1" == /* ]] || { echo "Usage: $0 /absolute/build-root" >&2; exit 2; }
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)
work=$1
export CC="${CC:-clang}" CXX="${CXX:-clang++}"
mkdir -p "$work"
prefix="$work/sdk"
fetch_github() {
    local node=$1 dest=$2 owner repo rev
    read -r owner repo rev < <(jq -er --arg n "$node" '.nodes[$n].locked | [.owner,.repo,.rev] | @tsv' "$root/flake.lock")
    [[ "$owner" =~ ^[A-Za-z0-9._-]+$ && "$repo" =~ ^[A-Za-z0-9._-]+$ && "$rev" =~ ^[a-f0-9]{40}$ ]]
    mkdir -p "$dest"
    curl -fsSL --retry 3 "https://codeload.github.com/$owner/$repo/tar.gz/$rev" -o "$dest.tar.gz"
    tar -xf "$dest.tar.gz" --strip-components=1 -C "$dest"
}
fetch_github vw "$work/vw"
patch --batch --forward --fuzz=0 -p1 -d "$work/vw" < "$root/packaging/common/vw-refresh-deadline.patch" >&2
fetch_github zwwm "$work/zwwm"

qjs_version=2026-06-04
qjs_digest=b376e839b322978313d929fd20663b11ba58b75df5a46c126dd19ea2fa70ad2a
curl -fsSL --retry 3 "https://bellard.org/quickjs/quickjs-$qjs_version.tar.xz" -o "$work/quickjs.tar.xz"
printf '%s  %s\n' "$qjs_digest" "$work/quickjs.tar.xz" | sha256sum -c - >&2
mkdir -p "$work/quickjs" "$prefix/lib" "$prefix/share/licenses/jes-shell"
tar -xf "$work/quickjs.tar.xz" --strip-components=1 -C "$work/quickjs"
(
    cd -- "$work/quickjs"
    src=(quickjs dtoa libregexp libunicode cutils)
    obj=()
    for f in "${src[@]}"; do
        "$CC" -std=gnu11 -O2 -fPIC -D_GNU_SOURCE -DCONFIG_VERSION="\"$qjs_version\"" -c "$f.c" -o "$f.o"
        obj+=("$f.o")
    done
    ar rcs "$prefix/lib/libquickjs.a" "${obj[@]}"
)
# The upstream static option currently only covers vw_core. Keep Facet
# private too so distro packages don't need an unpublished libvw-facet.
grep -q 'add_library(vw_facet SHARED ' "$work/vw/facet/CMakeLists.txt"
sed -i 's/add_library(vw_facet SHARED /add_library(vw_facet STATIC /' "$work/vw/facet/CMakeLists.txt"
cmake -S "$work/vw" -B "$work/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_INSTALL_LIBDIR=lib \
    -DZWAYLAND_ROOT="$work/zwwm" -DQUICKJS_INCLUDE_DIR="$work/quickjs" \
    -DQUICKJS_LIBRARY="$prefix/lib/libquickjs.a" \
    -DVW_STATIC=ON -DVW_WITH_FACET=ON -DVW_BUILD_CLI=OFF -DVW_BUILD_EXAMPLES=OFF \
    -DVW_ENABLE_SOFTWARE_FALLBACK=ON -DBUILD_TESTING=OFF >&2
cmake --build "$work/build" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}" >&2
cmake --install "$work/build" >&2
for name in vw zwwm quickjs; do
    install -m644 "$work/$name/LICENSE" "$prefix/share/licenses/jes-shell/$name"
done
printf '%s\n' "$prefix"

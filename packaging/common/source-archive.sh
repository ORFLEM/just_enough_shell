#!/usr/bin/env bash
# Build the one source archive the distro adapters consume. A real release
# should supply SOURCE_DATE_EPOCH from its reviewed commit.
set -euo pipefail
[[ $# == 1 && "$1" == /* ]] || { echo "Usage: $0 /absolute/path/jes-shell-0.1.0.tar.xz" >&2; exit 2; }
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)
out=$1
version=${JES_PACKAGE_VERSION:-0.1.0}
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || exit 2
[[ "$(basename -- "$out")" == "jes-shell-$version.tar.xz" && "$out" != "$root/"* ]] || exit 2
[[ ! -e "$out" ]] || { echo "Output already exists: $out" >&2; exit 1; }
epoch=${SOURCE_DATE_EPOCH:?Set SOURCE_DATE_EPOCH to the reviewed source timestamp}
[[ "$epoch" =~ ^[0-9]+$ ]] || exit 2
tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT
cd -- "$root"
# Explicit source roots, never personal configuration or local executables.
tar -cJf "$tmp" --sort=name --mtime="@$epoch" --owner=0 --group=0 --numeric-owner \
    --exclude=src/scripts/txt --transform="s|^|jes-shell-$version/|" \
    CMakeLists.txt LICENSE README.md flake.lock flake.nix documentation packaging src
cp -- "$tmp" "$out"

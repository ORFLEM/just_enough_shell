#!/usr/bin/env bash
# Thin adapter only. CMake is the package's complete file list.
set -euo pipefail

op=${1:-}
if [[ $# -lt 2 ]]; then
    echo "Usage: $0 configure <builddir> [cmake flags...] | build <builddir> | install <builddir> <DESTDIR>" >&2
    exit 2
fi
builddir=$2
case "$op" in
    configure)
        shift 2
        root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)
        cmake -S "$root" -B "$builddir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr "$@"
        ;;
    build)
        [[ $# == 2 ]] || exit 2
        cmake --build "$builddir" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
        ;;
    install)
        [[ $# == 3 && -n "$3" && "$3" = /* && "$3" != / ]] || exit 2
        DESTDIR="$3" cmake --install "$builddir"
        ;;
    *) exit 2 ;;
esac

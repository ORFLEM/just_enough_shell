#!/usr/bin/env bash
# ALT forbids ELF executables under /usr/share; preserve JES's asset API
# with relative symlinks to executables in the distro's libexec directory.
set -euo pipefail
[[ $# == 2 && "$1" == /* && "$1" != / && "$2" == /usr/* ]] || exit 2
root=$1
data="$root/usr/share/my-widget"
libexec="$root$2/jes-shell"
while IFS= read -r -d '' file; do
    readelf -h "$file" >/dev/null 2>&1 || continue
    rel=${file#"$data"/}
    dst="$libexec/$rel"
    mkdir -p -- "$(dirname -- "$dst")"
    target=$(realpath -m --relative-to="$(dirname -- "$file")" -- "$dst")
    mv -- "$file" "$dst"
    ln -s -- "$target" "$file"
done < <(find "$data" -type f -perm /111 -print0)

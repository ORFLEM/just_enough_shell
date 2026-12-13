#!/usr/bin/env bash
# Emit RPM ownership of exactly the files staged by cmake --install.
set -euo pipefail
[[ $# == 1 && -d "$1/usr" ]] || exit 2
cd -- "$1"
while IFS= read -r -d '' file; do
    case "$file" in
        usr|usr/bin|usr/share|usr/share/licenses) continue ;;
    esac
    case "$file" in
        *$'\n'*|*'"'*|*%*) echo "Cannot quote RPM package path: $file" >&2; exit 1 ;;
    esac
    if [[ -d "$file" && ! -L "$file" ]]; then
        printf '%%dir "/%s"\n' "$file"
    elif [[ "${JES_RPM_LEGACY_LICENSE:-0}" != 1 && "$file" == usr/share/licenses/* ]]; then
        printf '%%license "/%s"\n' "$file"
    else
        printf '"/%s"\n' "$file"
    fi
done < <(find usr -mindepth 1 -print0 | LC_ALL=C sort -z)

#!/usr/bin/env bash
# Resolve a Git tag or a manual release label to a native version and revision.
set -euo pipefail

case "${1-}" in
    tag) prefix=v ;;
    version) prefix= ;;
    *) echo "Usage: $0 {tag|version} LABEL" >&2; exit 2 ;;
esac
label=${2-}
if [[ $# != 2 || ! "$label" =~ ^${prefix}([0-9]+\.[0-9]+\.[0-9]+)(-([1-9][0-9]*))?$ ]]; then
    printf 'Invalid package %s %q; expected %sX.Y.Z or %sX.Y.Z-N (positive revision).\n' \
        "$1" "$label" "$prefix" "$prefix" >&2
    exit 2
fi
printf '%s %s\n' "${BASH_REMATCH[1]}" "${BASH_REMATCH[3]:-1}"

#!/usr/bin/env bash
set -euo pipefail
parser=$(dirname -- "${BASH_SOURCE[0]}")/release-version.sh

check() {
    local expected=$1 actual
    shift
    actual=$(bash "$parser" "$@")
    [[ "$actual" == "$expected" ]] || { printf 'Expected %q, got %q\n' "$expected" "$actual" >&2; exit 1; }
}
reject() {
    local diagnostic
    if diagnostic=$(bash "$parser" "$@" 2>&1); then
        printf 'Unexpectedly accepted: %s\n' "$*" >&2
        exit 1
    fi
    [[ "$diagnostic" == Invalid\ package\ * ]] || { printf 'Missing validation error: %s\n' "$diagnostic" >&2; exit 1; }
}

check '14.12.2026 1' tag v14.12.2026
check '14.12.2026 2' tag v14.12.2026-2
check '1.2.0 12' tag v1.2.0-12
check '1.2.0 1' version 1.2.0
check '1.2.0 3' version 1.2.0-3
for invalid in '' v1.2 v1.2.3-0 v1.2.3-02 v1.2.3-rc1 v1.2.3-2-3 v1.2.3-x 1.2.3; do
    reject tag "$invalid"
done
reject version v1.2.3
reject version '1.2.3-2; printf injected'
printf 'Release version tests passed\n'

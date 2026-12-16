#!/bin/sh
# A runnable fixture. Replace snapshot + the idle wait with one real IPC
# subscription; do not use serial timed queries as a subscription.
set -eu
snapshot() {
    printf '%s\n' '{"active_window":"WM adapter demo","keyboard_layout":"EN","workspaces":{"ws1":{"class":"active","icon":"1"}}}'
}
case "${1-}" in
    stream)
        snapshot
        exec sleep infinity
        ;;
    fixture)
        snapshot
        ;;
    *)
        printf '%s\n' 'Usage: wm-connect-base.sh stream|fixture' >&2
        exit 2
        ;;
esac

#!/usr/bin/env sh
: "${ICON_ACTIVE:=}" "${ICON_OCCUPIED:=}" "${ICON_EMPTY:=}"
export ICON_ACTIVE ICON_OCCUPIED ICON_EMPTY

snapshot() {
    active=$(hyprctl activeworkspace -j 2>/dev/null | jq -er '.id | numbers') || return
    hyprctl workspaces -j 2>/dev/null | jq -ec --argjson active "$active" '
        if type != "array" then empty else
        (map(select((.windows // 0) > 0) | .id)) as $occupied
        | reduce ([range(1;16), ($active | select(.>15))][]) as $i ({};
            .["ws\($i)"] =
                if $i == $active then {class:"active", icon:env.ICON_ACTIVE}
                elif ($occupied | index($i)) then {class:"occupied", icon:env.ICON_OCCUPIED}
                else {class:"empty", icon:env.ICON_EMPTY}
                end)
        end'
}

case "$1" in
    stream-ws-json)
        previous=
        while :; do
            if value=$(snapshot) && [ "$value" != "$previous" ]; then
                printf '%s\n' "$value"
                previous=$value
            fi
            sleep .05
        done
        ;;
    change-ws)
        [ -n "${2:-}" ] && hyprctl dispatch workspace "$2" >/dev/null 2>&1
        ;;
    --help) echo "Usage: $0 {stream-ws-json|change-ws ID}" ;;
    *) echo "Usage: $0 {stream-ws-json|change-ws ID}" >&2; exit 1 ;;
esac

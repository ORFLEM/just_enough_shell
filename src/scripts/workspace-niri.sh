#!/usr/bin/env sh
: "${ICON_ACTIVE:=}" "${ICON_OCCUPIED:=}" "${ICON_EMPTY:=}"
export ICON_ACTIVE ICON_OCCUPIED ICON_EMPTY

# Niri's numbered indices are per output. Only use the focused output's
# snapshot and never invent a click target for a nonexistent workspace.
snapshot() {
    niri msg -j workspaces 2>/dev/null | jq -ec '
      if type != "array" then empty else
      (map(select(.is_focused == true)) | first) as $focused
      | ($focused // (map(select(.is_active == true)) | first)) as $selected
      | ($selected.idx // 0) as $active
      | (map(select(.output == $selected.output))
          | map({key:(.idx|tostring),value:.}) | from_entries) as $by_idx
      | reduce ([range(1;16), ($active | select(.>15))][]) as $i ({};
          ($by_idx[($i|tostring)]) as $ws
          | .["ws\($i)"] =
              if $ws == null then {class:"invisible", icon:""}
              elif $i == $active then {class:"active", icon:env.ICON_ACTIVE}
              elif $ws.active_window_id != null then {class:"occupied", icon:env.ICON_OCCUPIED}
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
    *) echo "Usage: $0 {stream-ws-json}" >&2; exit 1 ;;
esac

#!/usr/bin/env bash
set -u
export ICON_ACTIVE="${ICON_ACTIVE:-}" ICON_OCCUPIED="${ICON_OCCUPIED:-}" ICON_EMPTY="${ICON_EMPTY:-}" ICON_URGENT="${ICON_URGENT:-}"
command -v jq >/dev/null || { echo "JES WM adapter requires jq" >&2; exit 1; }
emit() {
    local value
    value=$(snapshot) || return 0
    [[ -n "$value" && "$value" != "$previous" ]] || return 0
    printf '%s\n' "$value"
    previous=$value
}
valid_workspace() { [[ "${1:-}" =~ ^[1-9][0-9]{0,8}$ ]]; }
previous=''
snapshot() {
    local ws win kb
    ws=$(niri msg -j workspaces) && win=$(niri msg -j windows) && kb=$(niri msg -j keyboard-layouts) || return 1
    printf '%s\n' "$ws" "$win" "$kb" | jq -cse '
      def layout: if test("English|^(en_US|us)$") then "EN" elif test("Russian|^(ru_RU|ru)$") then "RU" else . end;
      select(length==3 and (.[0]|type)=="array" and (.[1]|type)=="array" and (.[2]|type)=="object")
      | .[0] as $all
      | (first($all[]|select(.is_focused==true)) // first($all[]|select(.is_active==true))) as $focused
      | ($focused.idx // 0) as $active
      | (reduce ($all[]|select(.output==$focused.output)) as $w ({}; .[$w.idx|tostring]=$w)) as $by_idx
      | {
        workspaces: (reduce ([range(1;16),($active|select(.>15))][]) as $i ({};
          ($by_idx[$i|tostring]) as $w
          | .["ws\($i)"] = (if $w==null then {class:"invisible",icon:""}
          elif $i==$active then {class:"active",icon:env.ICON_ACTIVE}
          elif $w.active_window_id!=null then {class:"occupied",icon:env.ICON_OCCUPIED}
          else {class:"empty",icon:env.ICON_EMPTY} end))),
        active_window: (first(.[1][]|select(.is_focused==true)|(.app_id // "")) // ""),
        keyboard_layout: ((.[2] | if (.current_idx|type)=="number" then (.names[.current_idx] // "") else "" end) | layout)
      }'
}
case "${1:-}" in
  stream)
    set -o pipefail
    niri msg -j event-stream |
    while IFS= read -r event; do
      # Initial WorkspacesChanged and subsequent relevant events are sent by niri.
      case "$event" in
        *'"WorkspacesChanged"'*|*'"WorkspaceActivated"'*|*'"WorkspaceActiveWindowChanged"'*|*'"WindowsChanged"'*|*'"WindowOpenedOrChanged"'*|*'"WindowClosed"'*|*'"WindowFocusChanged"'*|*'"KeyboardLayoutsChanged"'*|*'"KeyboardLayoutSwitched"'*) emit ;;
      esac
    done ;;
  change-workspace) valid_workspace "${2:-}" || exit 2; exec niri msg action focus-workspace "$2" ;;
  *) echo "Usage: $0 stream | change-workspace ID" >&2; exit 2 ;;
esac

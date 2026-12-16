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
    local ws focused win kb
    ws=$(hyprctl -j workspaces) && focused=$(hyprctl -j activeworkspace) &&
      win=$(hyprctl -j activewindow) && kb=$(hyprctl -j devices) || return 1
    printf '%s\n' "$ws" "$focused" "$win" "$kb" | jq -cse '
      def layout: if IN("English (US)", "English", "en_US", "us") then "EN" elif IN("Russian", "ru_RU", "ru") then "RU" else . end;
      select(length==4 and (.[0]|type)=="array" and (.[1]|type)=="object" and (.[2]|type)=="object" and (.[3]|type)=="object")
      | (.[1].id // 0) as $active | (.[0] | map(select((.windows // 0)>0) | .id)) as $occupied
      | {
        workspaces: (reduce ([range(1;16),($active|select(.>15))][]) as $i ({};
          .["ws\($i)"] = (if $i==$active then {class:"active",icon:env.ICON_ACTIVE}
          elif ($occupied|index($i)) then {class:"occupied",icon:env.ICON_OCCUPIED}
          else {class:"empty",icon:env.ICON_EMPTY} end))),
        active_window: (.[2].initialTitle // .[2].title // ""),
        keyboard_layout: ((first(.[3].keyboards[]? | select(.main==true) | .active_keymap) // .[3].keyboards[0].active_keymap // "") | layout)
      }'
}
case "${1:-}" in
  stream)
    command -v python3 >/dev/null || { echo "JES Hyprland adapter requires python3" >&2; exit 1; }
    signature="${HYPRLAND_INSTANCE_SIGNATURE:-}"
    [[ "$signature" =~ ^[a-zA-Z0-9._-]+$ && "$signature" != . && "$signature" != .. ]] || exit 1
    socket="${XDG_RUNTIME_DIR:-/run/user/$UID}/hypr/$signature/.socket2.sock"
    [[ -S "$socket" ]] || socket="/tmp/hypr/$signature/.socket2.sock"
    [[ -S "$socket" ]] || { echo "JES Hyprland IPC event socket missing" >&2; exit 1; }
    set -o pipefail
    python3 -u -c '
import socket, sys
with socket.socket(socket.AF_UNIX) as connection:
    connection.connect(sys.argv[1])
    print("jes-connected")
    with connection.makefile() as stream:
        for line in stream:
            sys.stdout.write(line)
' "$socket" |
    {
      while IFS= read -r event; do
        case "${event%%>>*}" in
          jes-connected|workspacev2|focusedmon|focusedmonv2|activewindowv2|openwindow|closewindow|movewindowv2|createworkspacev2|destroyworkspacev2|renameworkspace|moveworkspacev2|activespecialv2|activelayout|configreloaded|windowtitlev2|monitoraddedv2|monitorremovedv2) emit ;;
        esac
      done
    } ;;
  change-workspace) valid_workspace "${2:-}" || exit 2; exec hyprctl dispatch workspace "$2" ;;
  *) echo "Usage: $0 stream | change-workspace ID" >&2; exit 2 ;;
esac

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
    local workspaces tree inputs
    workspaces=$(swaymsg -r -t get_workspaces) && tree=$(swaymsg -r -t get_tree) && inputs=$(swaymsg -r -t get_inputs) || return 1
    printf '%s\n' "$workspaces" "$tree" "$inputs" | jq -cse '
      def app: sub("^(org\\.|app\\.)";"") | sub("\\.desktop$";"") | sub(".*\\.";"") | gsub("_";" ");
      select(length == 3 and (.[0]|type)=="array" and (.[1]|type)=="object" and (.[2]|type)=="array")
      | .[0] as $ws
      | (first($ws[] | select(.focused) | .num) // 0) as $active
      | {
        workspaces: (reduce ([range(1;16), ($active|select(.>15))][]) as $i ({};
          (first($ws[]|select(.num==$i)) // null) as $w
          | .["ws\($i)"] = (if $i==$active then {class:"active", icon:env.ICON_ACTIVE}
            elif $w.urgent then {class:"urgent",icon:env.ICON_URGENT}
            elif $w!=null then {class:"occupied",icon:env.ICON_OCCUPIED}
            else {class:"empty",icon:env.ICON_EMPTY} end))),
        active_app_id: (first(.[1] | .. | objects | select(.focused==true and (.type=="con" or .type=="floating_con")) | .app_id // .window_properties.class // "") // ""),
        active_window: ((first(.[1] | .. | objects | select(.focused==true and (.type=="con" or .type=="floating_con")) | .app_id // .window_properties.class // .name) // "") | app),
        keyboard_layout: ((first(.[2][] | select(.type=="keyboard") | .xkb_active_layout_name) // "") )
      }'
}
case "${1:-}" in
  stream)
    set -o pipefail
    emit # Real swaymsg -m does not guarantee a subscription acknowledgement on stdout.
    swaymsg -r -t subscribe -m '["workspace","window","input"]' |
    while IFS= read -r event; do
      # Coalesce irrelevant input changes; workspace/window updates include focus/close.
      case "$event" in *'"libinput_config"'*|*'"xkb_repeat"'*) continue ;; esac
      emit
    done ;;
  change-workspace) valid_workspace "${2:-}" || exit 2; exec swaymsg workspace number "$2" ;;
  *) echo "Usage: $0 stream | change-workspace ID" >&2; exit 2 ;;
esac

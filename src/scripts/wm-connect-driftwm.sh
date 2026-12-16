#!/usr/bin/env bash
set -euo pipefail

case "${1:-}" in
  stream)
    stdbuf -oL driftwm msg subscribe --json | jq -cn --unbuffered '
        def layout:
          (ascii_downcase) as $s |
          if ["us","en","english","usa","english(us)"] | index($s) then "EN"
          elif ["ru","russian"] | index($s) then "RU" else . end;
        def state:
          (.windows // []) as $windows
          | ([$windows[] | select(.is_focused == true)] | first // {}) as $focused
          | (if ($focused.app_id // "") != "" then $focused.app_id else ($focused.title // "") end) as $name
          | { workspaces:{}, windows:$windows, keyboard_layout:((.layout_short // "") | layout),
              active_window:($name | sub("[.]desktop$";"") | split(".") | (last // "") | gsub("_";" ")) }
            + (if ((.camera | type) == "array" and (.camera | length)>=2 and
                    ([.camera[0],.camera[1],.zoom] | all(type == "number")))
                 then {camera:{x:.camera[0],y:.camera[1],zoom:.zoom}} else {} end);
        foreach (inputs | .State? | objects | state) as $snapshot
          ({value:null,changed:false}; {value:$snapshot,changed:(.value != $snapshot)};
           select(.changed) | .value)
    '
    ;;
  focus-window)
    [[ $# == 2 && $2 =~ ^[0-9]+$ ]] || exit 2
    exec driftwm msg focus --id "$2"
    ;;
  move-camera)
    [[ $# == 3 && $2 =~ ^-?[0-9]+([.][0-9]+)?$ && $3 =~ ^-?[0-9]+([.][0-9]+)?$ ]] || exit 2
    exec driftwm msg camera "$2" "$3"
    ;;
  *) printf 'usage: %s {stream|focus-window ID|move-camera X Y}\n' "${0##*/}" >&2; exit 2 ;;
esac

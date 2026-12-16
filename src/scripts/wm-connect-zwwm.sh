#!/usr/bin/env bash
set -euo pipefail

snapshot(){
    local state next
    state=$(zwwmctl states -j) || return
    if (( facts_dirty )); then
        tags=$(zwwmctl tags -j) || return
        occupancy=$(zwwmctl windows -j) || return
        facts_dirty=0
    fi
    if (( outputs_dirty )); then
        outputs=$(zwwmctl outputs -j) || return
        outputs_dirty=0
    fi
    next=$(jq -ce --argjson tags "$tags" --argjson occupancy "$occupancy" --argjson outputs "$outputs" '
      def focused: (((.state // 0) / 4 | floor) % 2 == 1);
      def layout:
        (.group // 0) as $group
        | (.layout // .name // "") as $all
        | (($all|split(","))[$group] // $all)
        | gsub("^\\s+|\\s+$";"") | ascii_downcase
        | . as $entry
        | ([$entry | match("\\(([a-z]+)\\)")] | first? | .captures[0].string)
          // (if ($entry|length) <= 3 then $entry else $entry[0:2] end)
        | ascii_upcase | if . == "US" or . == "GB" then "EN" else . end;
      (.cameras // []) as $cameras
      | ($outputs.outputs // [] | map({key:(.id|tostring),value:.logical}) | from_entries) as $out
      | ([$tags.tags[]?.active] | unique) as $viewed
      | ([$occupancy.windows[]?.tag] | unique) as $occupied
      | {workspaces:(reduce range(1;16) as $i ({};
             .["ws\($i)"]={class:(if $i>9 then "invisible"
                elif $viewed|index($i) then "active"
                elif $occupied|index($i) then "occupied" else "empty" end),icon:""})),
          active_window:([.clients[]? | select(focused) | (.app_id // .title // "")] | first // ""),
          keyboard_layout:(.keyboard // {} | layout),
          windows:[.clients[]? | . as $w
            | ([$cameras[] | select(.output == $w.output)] | first) as $cam
            | select($cam != null)
            | ($cam.zoom | tonumber) as $z | select($z>0)
            | ($out[$w.output|tostring] // {x:0,y:0}) as $o
            | {position:[(($cam.x|tonumber)+(($w.x+$w.width/2-$o.x)/$z)),
                         -(($cam.y|tonumber)+(($w.y+$w.height/2-$o.y)/$z))],
               size:[($w.width/$z),($w.height/$z)],id:$w.id,app_id:$w.app_id,title:$w.title,is_focused:($w|focused)}]}
      + (([$cameras[] | select(.active)] | first) // $cameras[0] // null
         | if . == null then {} else
             . as $cam | ($out[$cam.output|tostring] // {width:0,height:0}) as $o
             | ($cam.zoom|tonumber) as $z
             | if $z <= 0 then {} else
                 {camera:{x:(($cam.x|tonumber)+$o.width/(2*$z)),y:-(($cam.y|tonumber)+$o.height/(2*$z)),zoom:$z}}
               end
           end)' <<< "$state") || return
    if [[ $next != "$previous" ]]; then printf '%s\n' "$next"; previous=$next; fi
}
stream(){
    local line rc previous='' tags='{}' occupancy='{}' outputs='{}' stamp=0 now pending=0
    local facts_dirty=1 outputs_dirty=1
    # Until the first event, wait indefinitely. While coalescing a burst,
    # one short deadline guarantees a trailing snapshot without idle polling.
    while :; do
        facts_dirty=1 outputs_dirty=1 pending=0 stamp=0
        snapshot || true
        while :; do
            rc=0
            if (( pending )); then IFS= read -r -t 0.12 line || rc=$?
            else IFS= read -r line || rc=$?
            fi
            if (( rc > 128 )); then
                pending=0; snapshot || true; continue
            elif (( rc != 0 )); then
                if (( pending )); then snapshot || true; fi
                break
            fi
            [[ -z $line ]] && continue
            case "$line" in
                *'"tag"'*|*'"window"'*) facts_dirty=1 ;;
                *'"output"'*|*'"config"'*) facts_dirty=1 outputs_dirty=1 ;;
            esac
            now=${EPOCHREALTIME/./}
            if (( now - stamp >= 120000 )); then
                stamp=$now pending=0; snapshot || true
            else
                pending=1
            fi
        done < <(exec stdbuf -oL zwwmctl events tag window camera output config keyboard -j)
        sleep 1
    done
}

case "${1:-}" in
  stream) stream ;;
  change-workspace)
    [[ $# == 2 && $2 =~ ^[1-9]$ ]] || exit 2
    exec zwwmctl dispatch tag "$2"
    ;;
  *) printf 'usage: %s {stream|change-workspace ID}\n' "${0##*/}" >&2; exit 2 ;;
esac

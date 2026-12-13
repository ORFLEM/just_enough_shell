#!/usr/bin/env bash
# zwwm-теги: у каждого выхода ровно ОДИН просматриваемый тег.
# В states: .tags[] = {connector, output, active}, где active — НОМЕР тега
# (1..9), а не битовая маска (см. CompositorServer::tags() -> output->active_tag).
# wsN = "active", если тег N смотрит хотя бы на один выход.
#
# Subscribe to small notifications and fetch tag/window state at most
# once per throttle interval (not a full state dump for every event).
set -u

if ! command -v zwwmctl &>/dev/null || ! command -v jq &>/dev/null; then
    echo "Error: zwwmctl or jq not found" >&2
    exit 1
fi

THROTTLE_MS=120
PENDING=0
LAST_EMIT=0
PREV=""

JQ_FILTER='
  ([.tags[]?.active] | unique) as $viewed
  | ($windows | [.windows[]?.tag] | unique) as $occupied
  | reduce range(1; 16) as $i ({};
      . + {("ws" + ($i | tostring)): {
          class: (if $i > 9 then "invisible"
                  elif ($viewed | index($i)) then "active"
                  elif ($occupied | index($i)) then "occupied"
                  else "empty" end),
          icon: "" }})
'

emit() {
    local out now windows
    now=$(date +%s%3N)
    if (( now - LAST_EMIT < THROTTLE_MS )); then
        PENDING=1
        return
    fi
    LAST_EMIT=$now
    windows=$(zwwmctl windows -j 2>/dev/null) || windows='{}'
    if ! out=$(zwwmctl tags -j 2>/dev/null | jq -c --argjson windows "$windows" "$JQ_FILTER" 2>/dev/null); then
        PENDING=1
        return
    fi
    PENDING=0
    if [[ -n "$out" && "$out" != "$PREV" ]]; then
        printf '%s\n' "$out"
        PREV="$out"
    fi
}

stream_tags() {
    while true; do
        emit
        while true; do
            if IFS= read -r -t 0.3 line; then
                [[ -z "$line" ]] && continue
                emit
            else
                if (( $? > 128 )); then   # таймаут read: flush пропущенных
                    if (( PENDING )); then LAST_EMIT=0; emit; fi
                else                       # EOF: zwwmctl умер, переподключаемся
                    break
                fi
            fi
        done < <(stdbuf -oL zwwmctl events tag output window -j 2>/dev/null)
        sleep 1
    done
}

case "$1" in
    "stream-json") stream_tags ;;
    "--help") echo "Usage: $0 stream-json" ;;
    *) echo "Usage: $0 stream-json"; exit 1 ;;
esac

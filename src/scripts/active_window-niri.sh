#!/usr/bin/env sh
# Emit JSON strings so a cleared app ID survives empty-line filtering in the bar.
if ! command -v niri >/dev/null 2>&1 || ! command -v jq >/dev/null 2>&1; then
    printf '%s\n' 'active_window-niri: niri or jq not found' >&2
    exit 1
fi

last_aw=''
while true; do
    if windows=$(niri msg -j windows 2>/dev/null) &&
        aw=$(printf '%s\n' "$windows" | jq -ce '
            select(type == "array")
            | (first(.[] | objects | select(.is_focused == true)) // {})
            | ((.app_id | strings) // "")
        ' 2>/dev/null) &&
        [ "$aw" != "$last_aw" ]; then
        printf '%s\n' "$aw"
        last_aw=$aw
    fi
    sleep 0.05
done

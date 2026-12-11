#!/usr/bin/env bash
# get-monitor-hz.sh - Возвращает частоту обновления основного монитора в Гц.

# Не используем `set -e`: niri/swaymsg/hyprctl могут быть установлены, но
# compositor не запущен, и их команды падают. `set -e` убил бы весь скрипт
# на первой неудачной ветке, до работающей wlr-randr.
# pipefail оставляем, но каждый probe обёрнут в `|| HZ=""`.

set -uo pipefail

HZ=""

# $1 = команда, $2 = jq-фильтр, $3 = делитель (1 для Гц, 1000 для мГц)
probe_hz() {
    local cmd="$1" filter="$2" div="${3:-1}"
    local raw
    # jq first() вместо `head -n1`: head шлёт SIGPIPE, и с pipefail это
    # тоже ненулевой exit, даже если данные получены.
    raw=$(eval "$cmd" 2>/dev/null | jq -r "first($filter)" 2>/dev/null) || return 1
    [[ -z "$raw" || "$raw" == "null" ]] && return 1
    awk -v v="$raw" -v d="$div" 'BEGIN { printf "%.0f\n", v / d }'
}

# 1. Niri — refresh_rate в миллигерцах
if [[ -z "$HZ" ]] && command -v niri &>/dev/null; then
    HZ=$(probe_hz "niri msg --json outputs" \
        '.[]? | select(.current_mode != null) | .current_mode.refresh_rate' 1000) || HZ=""
fi

# 2. Sway — refresh в миллигерцах
if [[ -z "$HZ" ]] && command -v swaymsg &>/dev/null; then
    HZ=$(probe_hz "swaymsg -t get_outputs -r" \
        '.[]? | select(.current_mode != null) | .current_mode.refresh' 1000) || HZ=""
fi

# 3. Hyprland — уже в герцах
if [[ -z "$HZ" ]] && command -v hyprctl &>/dev/null; then
    HZ=$(probe_hz "hyprctl monitors -j" \
        '.[0]?.refreshRate' 1) || HZ=""
fi

# 4. wlr-randr (driftwm, zwwm, sway-совместимые wlroots) — в герцах (float)
if [[ -z "$HZ" ]] && command -v wlr-randr &>/dev/null; then
    HZ=$(probe_hz "wlr-randr --json" \
        '.[]? | select(.modes != null) | .modes[]? | select(.current == true) | .refresh' 1) || HZ=""
fi

# 5. Fallback
echo "${HZ:-60}"

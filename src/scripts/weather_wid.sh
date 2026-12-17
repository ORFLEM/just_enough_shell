#!/usr/bin/env bash

CACHE_FILE="$HOME/.cache/JES/JES_weather_cache.json"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CACHE_TIMEOUT=600
CACHE_FALLBACK_TIMEOUT=43200

get_icon() {
    case $1 in
        01d) echo "";;   # clear sky day
        01n) echo "";;   # clear sky night
        02d|02n) echo "";; # few clouds
        03*|04*) echo "󰖐";; # clouds
        09*) echo "󰖖";;   # shower rain
        10d) echo "";;   # rain day
        10n) echo "";;   # rain night
        11*) echo "󰖓";;   # thunderstorm
        13*) echo "󰼶";;   # snow
        50*) echo "";;   # mist
        *) echo "";;     # default
    esac
}

get_weather_data() {
    local CITY="$1"

    local current
    current=$(python3 -B "$SCRIPT_DIR/weather_fetch.py" weather "$CITY") || return 1
    echo "$current" | jq -e '(.main.temp | type) == "number"' >/dev/null || return 1

    local temp feels humidity pressure wind icon_code icon desc
    temp=$(echo "$current" | jq -r '.main.temp | round')
    feels=$(echo "$current" | jq -r '.main.feels_like | round')
    humidity=$(echo "$current" | jq -r '.main.humidity')
    pressure=$(echo "$current" | jq -r '.main.pressure / 1.333 | round')
    wind=$(echo "$current" | jq -r '.wind.speed | round')
    icon_code=$(echo "$current" | jq -r '.weather[0].icon')
    icon=$(get_icon "$icon_code")
    desc=$(echo "$current" | jq -r '.weather[0].description | ascii_upcase')

    local forecast_raw
    forecast_raw=$(python3 -B "$SCRIPT_DIR/weather_fetch.py" forecast "$CITY" \
      | jq '
        .list
        | map(select(.dt_txt | contains("12:00:00")))
        | .[0:7]
        | map({
            day: ( .dt_txt | strptime("%Y-%m-%d %H:%M:%S") | strftime("%a") ),
            min: (.main.temp_min | round),
            max: (.main.temp_max | round),
            icon_code: ( .weather[0].icon ),
            desc: ( .weather[0].description )
          })
      ') || forecast_raw="[]"

    local forecast
    forecast=$(echo "$forecast_raw" | jq -c '.[]' | while read -r item; do
        code=$(echo "$item" | jq -r '.icon_code')
        glyph=$(get_icon "$code")
        echo "$item" | jq --arg glyph "$glyph" '. + {icon: $glyph}'
    done | jq -s '.')

    updated=$(date '+%H:%M')

    jq -n \
        --arg city "$CITY" \
        --arg temp "$temp" \
        --arg feels "$feels" \
        --arg humidity "$humidity" \
        --arg pressure "$pressure" \
        --arg wind "$wind" \
        --arg icon "$icon" \
        --arg icon_code "$icon_code" \
        --arg desc "$desc" \
        --arg updated "$updated" \
        --argjson forecast "$forecast" \
        '{
            city: $city,
            temp: $temp,
            feels: $feels,
            humidity: $humidity,
            pressure: $pressure,
            wind: $wind,
            icon: $icon,
            icon_code: $icon_code,
            desc: $desc,
            updated: $updated,
            forecast: $forecast
        }'
}

update_cache() {
    local data
    data=$(get_weather_data "$1")
    [ -z "$data" ] && return 1
    local tmp
    mkdir -p -- "${CACHE_FILE%/*}" || return 1
    tmp=$(mktemp "${CACHE_FILE}.XXXXXX") || return 1
    if ! printf '%s\n' "$data" > "$tmp" || ! mv -fT -- "$tmp" "$CACHE_FILE"; then
        rm -f -- "$tmp"
        return 1
    fi
    printf '%s\n' "$data"
}

CITY=$(python3 -B "$SCRIPT_DIR/weather_fetch.py" city) || exit 0
[[ -n "$CITY" ]] || exit 0
cache_matches_city() {
    [[ -f "$CACHE_FILE" ]] &&
        jq -e --arg city "$CITY" 'type == "object" and .city == $city' "$CACHE_FILE" >/dev/null 2>&1
}

if cache_matches_city; then
    cache_age=$(($(date +%s) - $(stat -c %Y "$CACHE_FILE")))
    if [ "$cache_age" -lt "$CACHE_TIMEOUT" ]; then
        cat "$CACHE_FILE"
        exit 0
    fi
fi

new_data=$(update_cache "$CITY")
if [ $? -eq 0 ] && [ -n "$new_data" ]; then
    echo "$new_data"
    exit 0
fi

if cache_matches_city; then
    cache_age=$(($(date +%s) - $(stat -c %Y "$CACHE_FILE")))
    if [ "$cache_age" -lt "$CACHE_FALLBACK_TIMEOUT" ]; then
        cat "$CACHE_FILE"
        exit 0
    fi
fi

exit 0

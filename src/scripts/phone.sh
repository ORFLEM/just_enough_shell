#!/usr/bin/env bash

prev_json=""

while true; do
  # Получаем имя и ID первого подключённого устройства (берём первый элемент)
  name=$(kdeconnect-cli -a --name-only 2>/dev/null | head -n1)
  id=$(kdeconnect-cli -a --id-only 2>/dev/null | head -n1)
  
  if [[ -z "$id" ]]; then
    # Если устройство не найдено – выводим null
    current_json='{"name":"null","charge":null,"isCharging":null,"icon":null}'
  else
    # Получаем заряд и статус зарядки через dbus
    charge=$(dbus-send --print-reply --dest=org.kde.kdeconnect /modules/kdeconnect/devices/$id/battery org.freedesktop.DBus.Properties.Get string:org.kde.kdeconnect.device.battery string:charge 2>/dev/null | grep "int32" | awk '{print $3}')
    ch_stat=$(dbus-send --print-reply --dest=org.kde.kdeconnect /modules/kdeconnect/devices/$id/battery org.freedesktop.DBus.Properties.Get string:org.kde.kdeconnect.device.battery string:isCharging 2>/dev/null | grep "boolean" | awk '{print $3}')

    # Выбор иконки (как в оригинале)
    stat=""
    if [[ $charge -lt 20 && $ch_stat == "true" ]]; then
      stat="󰢜"
    elif [[ $charge -lt 30 && $ch_stat == "true" ]]; then
      stat="󰂆"
    elif [[ $charge -lt 40 && $ch_stat == "true" ]]; then
      stat="󰂇"
    elif [[ $charge -lt 50 && $ch_stat == "true" ]]; then
      stat="󰂈"
    elif [[ $charge -lt 60 && $ch_stat == "true" ]]; then
      stat="󰢝"
    elif [[ $charge -lt 70 && $ch_stat == "true" ]]; then
      stat="󰂉"
    elif [[ $charge -lt 80 && $ch_stat == "true" ]]; then
      stat="󰢞"
    elif [[ $charge -lt 90 && $ch_stat == "true" ]]; then
      stat="󰂊"
    elif [[ $charge -lt 100 && $ch_stat == "true" ]]; then
      stat="󰂋"
    elif [[ $charge == 100 && $ch_stat == "true" ]]; then
      stat="󰂅"
    elif [[ $charge -lt 20 && $ch_stat == "false" ]]; then
      stat="󰁺"
    elif [[ $charge -lt 30 && $ch_stat == "false" ]]; then
      stat="󰁻"
    elif [[ $charge -lt 40 && $ch_stat == "false" ]]; then
      stat="󰁼"
    elif [[ $charge -lt 50 && $ch_stat == "false" ]]; then
      stat="󰁽"
    elif [[ $charge -lt 60 && $ch_stat == "false" ]]; then
      stat="󰁾"
    elif [[ $charge -lt 70 && $ch_stat == "false" ]]; then
      stat="󰁿"
    elif [[ $charge -lt 80 && $ch_stat == "false" ]]; then
      stat="󰂀"
    elif [[ $charge -lt 90 && $ch_stat == "false" ]]; then
      stat="󰂁"
    elif [[ $charge -lt 100 && $ch_stat == "false" ]]; then
      stat="󰂂"
    elif [[ $charge == 100 && $ch_stat == "false" ]]; then
      stat="󰁹"
    fi

    # Missing battery telemetry must not suppress a live KDE Connect link.
    [[ "$charge" =~ ^(0|[1-9][0-9]?|100)$ ]] || charge=null
    [[ "$ch_stat" == true || "$ch_stat" == false ]] || ch_stat=null
    if ! current_json=$(jq -cn --arg name "$name" --argjson charge "$charge" \
      --argjson charging "$ch_stat" --arg icon "$stat" \
      '{name:$name, charge:$charge, isCharging:$charging, icon:$icon}') || [[ -z "$current_json" ]]; then
      sleep 1
      continue
    fi
  fi

  # Выводим только при изменении состояния
  if [[ "$current_json" != "$prev_json" ]]; then
    echo "$current_json"
    prev_json="$current_json"
  fi

  sleep 1
done

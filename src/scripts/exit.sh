#!/usr/bin/env sh

if [ "$XDG_CURRENT_DESKTOP" == "sway" ]; then
    pkill -f persway
    swaymsg exit
elif [ "$XDG_CURRENT_DESKTOP" == "Hyprland" ]; then
    hyprctl dispatch exit
elif [ "$XDG_CURRENT_DESKTOP" == "zwm" ]; then
    zwmctl exit
elif [ "$XDG_CURRENT_DESKTOP" == "niri" ]; then
    niri msg action quit
elif [ "$XDG_CURRENT_DESKTOP" == "driftwm" ]; then
    pkill driftwm
elif [ "$XDG_CURRENT_DESKTOP" == "zwwm" ]; then
    pkill zwwm
else
    echo "Неизвестный композитор или запущен из TTY"
fi

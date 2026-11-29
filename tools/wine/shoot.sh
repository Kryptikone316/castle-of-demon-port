#!/bin/bash
# Runs the ORIGINAL zg.exe under Wine on a hidden display (host side, started with flatpak-spawn --host).
# usage: shoot.sh <name> <step>...   steps: sleep:<s>  shot:<label>  tap:<key>  down:<key>  up:<key>
# Uses a private Wine prefix and a copy of the game in <work>/wine/. One run at a time.
ROOT=$(cd "$(dirname "$0")/../.." && pwd); W=$ROOT/wine; OUT=$W/shots/$1; shift; mkdir -p "$OUT"
DFILE=$(mktemp "$W/.display.XXXXXX")
Xvfb -displayfd 3 -screen 0 800x600x${DEPTH:-24} >/dev/null 2>&1 3>"$DFILE" &
XP=$!
for i in $(seq 50); do [ -s "$DFILE" ] && break; sleep 0.1; done
D=$(cat "$DFILE"); rm -f "$DFILE"; [ -n "$D" ] || { echo "no virtual display"; exit 1; }
export DISPLAY=:$D WINEPREFIX=$W/prefix WINEDEBUG=-all,+msgbox WINEDLLOVERRIDES="mscoree,mshtml=d"
cleanup() { wineserver -k 2>/dev/null; kill $XP 2>/dev/null; wait $XP 2>/dev/null; }
trap cleanup EXIT; trap 'exit 130' INT TERM HUP
cd "$W/game"
wine zg.exe -wm window > "$OUT/wine.log" 2>&1 &
WP=$!
for step in "$@"; do
  k=${step%%:*}; v=${step#*:}
  case $k in
    sleep) sleep "$v" ;;
    shot)  ffmpeg -loglevel error -y -f x11grab -draw_mouse 0 -video_size 800x600 -i :$D -frames:v 1 "$OUT/$v.png" ;;
    tap)   xdotool keydown "$v"; sleep 0.12; xdotool keyup "$v" ;;
    down)  xdotool keydown "$v" ;;
    up)    xdotool keyup "$v" ;;
  esac
done
for id in $(xdotool search --onlyvisible --name "" 2>/dev/null); do echo "window $id '$(xdotool getwindowname $id)' $(xdotool getwindowgeometry $id | tr '\n' ' ')"; done
kill -0 $WP 2>/dev/null && echo "game still running" || echo "game has exited"

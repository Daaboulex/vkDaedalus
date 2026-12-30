#!/usr/bin/env bash
set -euo pipefail

runs=$HOME/.local/state/vkdaedalus/runs
heroic=$HOME/.config/heroic
faugus=$HOME/.local/share/faugus-launcher/games.json
lutris=$HOME/.local/share/lutris
logs=$HOME/logs
game=$HOME/games/aurora/start.sh

pass() { echo "PASS $1"; }

fail() {
  echo "FAIL $1"
  tail -n +1 "$logs"/*.log
  exit 1
}

closed() {
  kill "$2" 2>/dev/null || true
  for _ in $(seq 30); do
    if ! kill -0 "$2" 2>/dev/null; then
      wait "$2" || true
      return
    fi
    sleep 0.5
  done
  echo "NOTE $1 was asked to close and still ran 15 s later, so it was killed. Its last lines:"
  tail -n 20 "$logs/$3.log"
  kill -KILL "$2"
  wait "$2" || true
}

if [ -z "${LAUNCHERS_SESSION-}" ]; then
  export LAUNCHERS_SESSION=1 WAYLAND_DISPLAY=launchers GDK_BACKEND=wayland LC_ALL=C.UTF-8
  XDG_RUNTIME_DIR=$(mktemp -d)
  export XDG_RUNTIME_DIR
  VK_DRIVER_FILES=$(echo /run/opengl-driver/share/vulkan/icd.d/lvp_icd.*.json)
  export VK_DRIVER_FILES
  mkdir -p "$logs"
  weston --backend=headless --renderer=pixman --width=1280 --height=800 --socket=launchers >"$logs/weston.log" 2>&1 &
  weston=$!
  for _ in $(seq 100); do [ -S "$XDG_RUNTIME_DIR/launchers" ] && break || sleep 0.2; done
  status=0
  dbus-run-session -- "$0" || status=$?
  closed Weston "$weston" weston
  exit "$status"
fi

started_with_the_layer() {
  until [ -s "$runs/vkcube.conf" ]; do
    [ "$SECONDS" -lt 1000 ] || fail "$1 had started no game with the layer when the time for the whole test ran out"
    sleep 0.5
  done
  grep -qx "game = $2" "$runs/vkcube.conf" || fail "$1's game was recorded as: $(cat "$runs/vkcube.conf")"
  mv "$runs/vkcube.conf" "$logs/$1.record"
  pass "$1 started its game with the layer, which recorded it as $2"
}

refused_while_open() {
  for _ in $(seq 120); do
    for way in off on; do
      if ! vkdaedalus-games "$way" "$2" >"$logs/refused.txt" 2>&1; then
        grep -q "$1 is running" "$logs/refused.txt" || fail "with $1 open: $(cat "$logs/refused.txt")"
        pass "with $1 open its game is not switched"
        return
      fi
    done
    sleep 0.5
  done
  fail "$1 was open and its game was switched all the same"
}

lutris_downloads_this_on_its_first_start=$lutris/runners/retroarch/info
mkdir -p "$(dirname "$game")" "$heroic/sideload_apps" "$(dirname "$faugus")" "$lutris_downloads_this_on_its_first_start"
printf '#!/bin/sh\nexec vkcube --wsi wayland --c 60\n' >"$game"
chmod +x "$game"

lutris --list-games --json >"$logs/lutris-first.log" 2>&1
sqlite3 "$lutris/pga.db" "INSERT INTO games (id, name, slug, runner, installed, configpath) VALUES (1, 'Aurora Drift: Director''s Cut', 'aurora-drift', 'linux', 1, 'aurora-drift-1')"
printf 'game:\n  exe: %s\nsystem:\n  prefix_command: env LAUNCHER_KEPT=1\n' "$game" >"$lutris/games/aurora-drift-1.yml"
cat >"$heroic/sideload_apps/library.json" <<JSON
{"games":[{"runner":"sideload","app_name":"aurora01","title":"Aurora Drift","install":{"executable":"$game","platform":"linux","is_dlc":false},"folder_name":"$(dirname "$game")","art_cover":"","art_square":"","is_installed":true,"canRunOffline":true}]}
JSON
cat >"$faugus" <<JSON
[{"gameid": "aurora-drift", "title": "Aurora Drift", "path": "$game", "prefix": "", "launch_arguments": "", "game_arguments": "", "mangohud": "", "gamemode": "", "runner": "Linux-Native", "disable_umu": true, "playtime": 0, "hidden": false}]
JSON
cp "$lutris/games/aurora-drift-1.yml" "$logs/lutris-before.yml"

keys="lutris:1 heroic:aurora01 faugus:aurora-drift"
[ "$(vkdaedalus-games | cut -f1,2 | tr '\t\n' '= ')" = "lutris:1=off heroic:aurora01=off faugus:aurora-drift=off " ] \
  || fail "the list is: $(vkdaedalus-games)"
pass "the games of the three launchers are listed"
# shellcheck disable=SC2086
vkdaedalus-games on $keys >"$logs/on.log"

lutris >"$logs/lutris-window.log" 2>&1 &
window=$!
lutris lutris:rungameid/1 >"$logs/lutris.log" 2>&1 &
started_with_the_layer Lutris "lutris:Aurora Drift: Director's Cut"
vkdaedalus-games off lutris:1 >"$logs/off.log" 2>&1 || fail "with Lutris open: $(cat "$logs/off.log")"
printf 'game:\n  exe: %s\nsystem:\n  prefix_command: env LAUNCHER_KEPT=1\n' "$game" | sed "s/env LAUNCHER_KEPT=1/'env LAUNCHER_KEPT=1'/" | cmp - "$lutris/games/aurora-drift-1.yml" \
  || fail "switched off, Lutris's file is: $(cat "$lutris/games/aurora-drift-1.yml")"
pass "with Lutris open its game is switched off and keeps its own prefix"
closed Lutris "$window" lutris-window

heroic --no-sandbox --ozone-platform=wayland --use-angle=swiftshader "heroic://launch?appName=aurora01&runner=sideload" >"$logs/heroic.log" 2>&1 &
window=$!
started_with_the_layer Heroic heroic:aurora01
refused_while_open Heroic heroic:aurora01
closed Heroic "$window" heroic

faugus-launcher --game aurora-drift >"$logs/faugus.log" 2>&1 &
started_with_the_layer Faugus faugus:aurora-drift
faugus-launcher >"$logs/faugus-window.log" 2>&1 &
window=$!
refused_while_open "Faugus Launcher" faugus:aurora-drift
closed "Faugus Launcher" "$window" faugus-window

vkdaedalus-games off heroic:aurora01 faugus:aurora-drift >"$logs/off.log" 2>&1 || fail "with both closed: $(cat "$logs/off.log")"
[ "$(vkdaedalus-games | grep -c "$(printf '\toff\t')")" = 3 ] || fail "the list is: $(vkdaedalus-games)"
pass "with both closed their games are switched off"

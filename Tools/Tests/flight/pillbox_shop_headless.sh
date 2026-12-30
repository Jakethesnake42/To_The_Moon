#!/bin/bash
# Headless Pillbox P3 shop test, gameplay-coder: ttm.PillboxShopTest (Source/ToTheMoon/Flight/PillboxShopTest.cpp) on
# -game -nullrhi -unattended listen servers of Lvl_CargoRun. The editor must be CLOSED (the Editor DLLs).
# It writes the -unattended TEST company saves (TTM_Test_Company_1 and _2, never the real ones): run it ALONE.
#   2p:    host + client: the unlock after three hazard-pay statements (a TOTAL LOSS not counted), the line once, the
#          Hangar purchase, RETURN with the client seated (put down first), a restart, CompanyLoad (same, other, back)
#   late:  latehost unlocks and buys it alone and restarts, then lateclient joins (the parts, no puff, no line)
# Usage: bash Tools/Tests/flight/pillbox_shop_headless.sh [2p] [late]   (default both)
#   OUT=<dir> (default Saved/PillboxShopTest)  PORT=7777  FPS=60  LAG=0  MAP=/Game/Maps/Test/Lvl_CargoRun
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/PillboxShopTest}"
FPS="${FPS:-60}"; LAG="${LAG:-0}"; PORT="${PORT:-7777}"
MAP="${MAP:-/Game/Maps/Test/Lvl_CargoRun}"
PARTS=("$@"); [ ${#PARTS[@]} -eq 0 ] && PARTS=(2p late)
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
ARGS=(-game -nullrhi -nosound -unattended -nosplash -NoVerifyGC -port=$PORT)
FAIL=0
loss=2; [ "$LAG" = "0" ] && loss=0

result() {
  local log="$1" name="$2"
  local line; line=$(grep -a "SHOPTEST \(PASS\|FAIL\) " "$log" 2>/dev/null | tail -1 | sed 's/.*SHOPTEST //')
  printf "%-14s %s\n" "$name" "${line:-NO RESULT (see $log)}"
  grep -a "SHOPTEST BAD " "$log" 2>/dev/null | sed 's/.*SHOPTEST /    /' | cut -c1-300
  case "$line" in PASS*) ;; *) FAIL=1;; esac
}

for part in "${PARTS[@]}"; do
  hrole=host; crole=client
  [ "$part" = "late" ] && { hrole=latehost; crole=lateclient; }
  slog="$OUT/shop_${part}_host_lag${LAG}.log"; clog="$OUT/shop_${part}_client_lag${LAG}.log"
  rm -f "$slog" "$clog"
  timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$slog")" \
    -ExecCmds="t.MaxFPS $FPS,ttm.PillboxShopTest $hrole quit" >/dev/null 2>&1 &
  spid=$!
  if [ "$part" = "late" ]; then
    for i in $(seq 1 300); do grep -aq "SHOPLATE ready" "$slog" 2>/dev/null && break; kill -0 $spid 2>/dev/null || break; sleep 1; done
  else
    sleep 20
  fi
  timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "127.0.0.1:$PORT" "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$clog")" \
    -ExecCmds="t.MaxFPS $FPS,ttm.PillboxShopTest $crole quit" >/dev/null 2>&1 &
  cpid=$!
  wait $spid
  for i in $(seq 1 60); do kill -0 $cpid 2>/dev/null || break; sleep 1; done
  kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
  result "$slog" "$part host"; result "$clog" "$part client"
done
exit $FAIL

#!/bin/bash
# Headless V2 limp body and crew carry test, physics-netcode: a -game -nullrhi listen server on Lvl_CargoRun (the host is
# the carrier) plus one client process (the body, holding W the whole run) with emulated lag. The server runs
# ttm.CrewBodyTest server (Source/ToTheMoon/Physics/CrewBodyTest.cpp): limp, carry to the rear door plane, set down,
# toss, waking, woozy x0.5, and the body with no controller. Real time (t.MaxFPS 60). The editor must be CLOSED.
#   LAGS="0 100 200"   client -PktLag (ms) runs, each with -PktLoss 2 (0 for the 0 ms run)
#   OUT=<dir>          absolute log folder (default Saved/CrewBody)
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/CrewBody}"
LAGS="${LAGS:-0 100 200}"
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
rc=0
for lag in $LAGS; do
  loss=2; [ "$lag" = "0" ] && loss=0
  slog="$OUT/server_${lag}.log"; clog="$OUT/client_${lag}.log"
  rm -f "$slog" "$clog"
  timeout 300 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -log -abslog="$(win "$slog")" -ExecCmds="t.MaxFPS 60,ttm.CrewBodyTest server quit" >/dev/null 2>&1 &
  spid=$!
  sleep 20
  timeout 240 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -PktLag=$lag -PktLoss=$loss -log -abslog="$(win "$clog")" \
    -ExecCmds="t.MaxFPS 60,ttm.CrewBodyTest client quit" >/dev/null 2>&1 &
  cpid=$!
  wait $spid 2>/dev/null
  kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
  line=$(grep -a "CREWTEST \(PASS\|FAIL\)" "$slog" 2>/dev/null | tail -1 | sed 's/.*CREWTEST //')
  corr=$(grep -a "CREWWATCH" "$clog" 2>/dev/null | tail -1 | sed 's/.*CREWWATCH //')
  printf "lag %-4s %s [client %s]\n" "$lag" "${line:-NO RESULT (see $slog)}" "${corr:-no watch line}"
  echo "$line" | grep -q "^PASS" || rc=1
done
exit $rc

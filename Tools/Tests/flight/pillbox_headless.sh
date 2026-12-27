#!/bin/bash
# Headless Pillbox P1 test, gameplay-coder: ttm.PillboxTest (Source/ToTheMoon/Flight/PillboxTest.cpp) on -game -nullrhi
# -unattended listen servers of Lvl_CargoRun. The editor must be CLOSED (the Editor DLLs). Every process forces
# UPG_Pillbox on (ttm.Upgrade.Force pillbox on: per process, never saved). A level with no PB_PillboxTurret gets one
# spawned on the cap by the server for the test.
#   solo: the host alone (man, look round, collar, drop out, blackout, off-block, pilot and copilot limits)
#   measure: PillboxMeasure on through a full field with the host on the gun (MROCK / MFIELD lines)
#   2p:   host + client (127.0.0.1): the client mans, looks, hits the collar, drops, mans again and quits seated
# Usage: bash Tools/Tests/flight/pillbox_headless.sh [solo] [2p] [measure]      (default solo 2p)
#   OUT=<dir>  (default Saved/PillboxTest)   FPS=60   LAG=0 (the client's -PktLag ms; -PktLoss 2 when LAG > 0)
#   MAP=/Game/Maps/Test/Lvl_CargoRun
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/PillboxTest}"
FPS="${FPS:-60}"; LAG="${LAG:-0}"
MAP="${MAP:-/Game/Maps/Test/Lvl_CargoRun}"
PARTS=("$@"); [ ${#PARTS[@]} -eq 0 ] && PARTS=(solo 2p)
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
ARGS=(-game -nullrhi -nosound -unattended -nosplash -NoVerifyGC)
FAIL=0

result() {
  local log="$1" name="$2"
  local line; line=$(grep -a "PILLBOXTEST \(PASS\|FAIL\) " "$log" 2>/dev/null | tail -1 | sed 's/.*PILLBOXTEST //')
  printf "%-12s %s\n" "$name" "${line:-NO RESULT (see $log)}"
  grep -a "PILLBOXTEST BAD " "$log" 2>/dev/null | sed 's/.*PILLBOXTEST /    /' | cut -c1-300
  case "$line" in PASS*) ;; *) FAIL=1;; esac
}

for part in "${PARTS[@]}"; do
  if [ "$part" = "solo" ]; then
    log="$OUT/pillbox_solo.log"; rm -f "$log"
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -log -abslog="$(win "$log")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxTest solo quit" >/dev/null 2>&1
    result "$log" "solo"
  elif [ "$part" = "measure" ]; then
    log="$OUT/pillbox_measure.log"; rm -f "$log"
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -log -abslog="$(win "$log")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxTest measure quit" >/dev/null 2>&1
    result "$log" "measure"
    rocks=$(grep -ac "\[Pillbox\] MROCK " "$log"); fields=$(grep -ac "\[Pillbox\] MFIELD " "$log")
    printf "%-12s %s MROCK lines, %s MFIELD lines\n" "measure" "$rocks" "$fields"
    [ "$rocks" -gt 0 ] && [ "$fields" -gt 0 ] || FAIL=1
  elif [ "$part" = "2p" ]; then
    slog="$OUT/pillbox_2p_host_lag${LAG}.log"; clog="$OUT/pillbox_2p_client_lag${LAG}.log"
    rm -f "$slog" "$clog"
    loss=2; [ "$LAG" = "0" ] && loss=0
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -log -abslog="$(win "$slog")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxTest host quit" >/dev/null 2>&1 &
    spid=$!
    sleep 20
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$clog")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxTest client quit" >/dev/null 2>&1 &
    cpid=$!
    wait $spid
    for i in $(seq 1 30); do kill -0 $cpid 2>/dev/null || break; sleep 1; done
    kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
    result "$slog" "2p host"
    result "$clog" "2p client"
  fi
done
exit $FAIL

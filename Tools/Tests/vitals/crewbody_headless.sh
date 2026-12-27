#!/bin/bash
# Headless V2 limp body and crew carry test, physics-netcode: a -game -nullrhi listen server on Lvl_CargoRun (the host is
# the carrier) plus one client process (the body, holding W the whole run) with emulated lag. The server runs
# ttm.CrewBodyTest server (Source/ToTheMoon/Physics/CrewBodyTest.cpp): limp, carry to the rear door plane, set down,
# toss, waking, woozy x0.5, the body with no controller, and (V3) its re-possess; the client checks its own view (the blackout without a
# correction or a camera under the floor, a smooth lift, no big snap after a carry ends). Real time (t.MaxFPS 60). The editor must be CLOSED.
#   LAGS="0 100 200"   client -PktLag (ms) runs, each with -PktLoss 2 (0 for the 0 ms run); a repeated lag gets its own
#                      logs (server_100.log, server_100_2.log, ...)
#   OUT=<dir>          absolute log folder (default Saved/CrewBody)
#   PRE="cmd,cmd,"     console commands run first on both processes, each with a trailing comma
#   MODE=cycle         only the fast unpossess and re-possess with an old stamp, then the re-possess after the owner's
#                      copy was culled (ttm.CrewBodyTest ... cycle); logs
#                      cycle_server_<lag>.log / cycle_client_<lag>.log
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/CrewBody}"
LAGS="${LAGS:-0 100 200}"
PRE="${PRE:-}"
MODE="${MODE:-}"
ARG=""; PFX=""; [ "$MODE" = "cycle" ] && { ARG="cycle "; PFX="cycle_"; }
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
rc=0
seen=" "
for lag in $LAGS; do
  loss=2; [ "$lag" = "0" ] && loss=0
  n=$(echo $seen | tr ' ' '\n' | grep -cx "$lag"); seen="$seen$lag "
  tag="$lag"; [ "$n" -gt 0 ] && tag="${lag}_$((n + 1))"
  slog="$OUT/${PFX}server_${tag}.log"; clog="$OUT/${PFX}client_${tag}.log"
  rm -f "$slog" "$clog"
  timeout 300 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -log -abslog="$(win "$slog")" -ExecCmds="t.MaxFPS 60,${PRE}ttm.CrewBodyTest server ${ARG}quit" >/dev/null 2>&1 &
  spid=$!
  sleep 20
  timeout 240 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -PktLag=$lag -PktLoss=$loss -log -abslog="$(win "$clog")" \
    -ExecCmds="t.MaxFPS 60,${PRE}ttm.CrewBodyTest client ${ARG}quit" >/dev/null 2>&1 &
  cpid=$!
  wait $spid 2>/dev/null
  kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
  line=$(grep -a "CREWTEST \(PASS\|FAIL\)" "$slog" 2>/dev/null | tail -1 | sed 's/.*CREWTEST //')
  corr=$(grep -a "CREWWATCH \(t \|corrections\)" "$clog" 2>/dev/null | tail -1 | sed 's/.*CREWWATCH //')
  # The owner's own view (blackout, each carry and its end): CREWWATCH ok|FAIL lines from the client
  cfail=""
  grep -aq "CREWWATCH FAIL" "$clog" 2>/dev/null && cfail="client FAIL"
  if [ "$MODE" != "cycle" ]; then
    grep -aq "CREWWATCH ok blackout" "$clog" 2>/dev/null || cfail="${cfail:-client FAIL} (no blackout check line)"
    grep -aq "CREWWATCH ok repossess" "$clog" 2>/dev/null || cfail="${cfail:-client FAIL} (no repossess check line)"
  fi
  verdict="PASS"
  echo "$line" | grep -q "^PASS" || verdict="FAIL (server)"
  [ "$MODE" = "cycle" ] || grep -aq "CREWTEST ok ring: reeled" "$slog" 2>/dev/null || verdict="FAIL (no V4 ring reel check line)"
  # The fast re-possess with the owner's old moves in flight: both checks must have run
  grep -aq "CREWTEST \(ok\|FAIL\) fast re-possess 1" "$slog" 2>/dev/null || verdict="FAIL (no fast re-possess check line)"
  # The re-possess after the owner's copy of the body was culled and came back fresh
  grep -aq "CREWTEST \(ok\|FAIL\) cull re-possess" "$slog" 2>/dev/null || verdict="FAIL (no cull re-possess check line)"
  [ -n "$cfail" ] && verdict="FAIL (${cfail})"
  # The ragdoll's wait for the Limp move must end by the move, never by the cap (CrewBody.cpp), on either machine
  grep -aq "ragdoll on without the Limp move" "$slog" "$clog" 2>/dev/null && verdict="FAIL (a ragdoll wait ended by the cap)"
  [ "$verdict" = "PASS" ] || rc=1
  printf "lag %-6s %s: %s [client %s]\n" "$tag" "$verdict" "${line:-NO RESULT (see $slog)}" "${corr:-no watch line}"
  grep -a "CREWWATCH \(ok\|FAIL\)" "$clog" 2>/dev/null | sed 's/.*CREWWATCH /         client /'
done
exit $rc

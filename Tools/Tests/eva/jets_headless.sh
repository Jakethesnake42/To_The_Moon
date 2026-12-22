#!/bin/bash
# Headless F6e-1 Gibby Jets test, physics-netcode: runs ttm.EvaJetTest (Source/ToTheMoon/EVA/EvaJetTest.cpp) on the
# listen host's pawn in a -game -nullrhi process on Lvl_CargoRun, once per fixed step rate. The editor must be CLOSED.
#   RATES="30 60 120"  the fixed step rates (default all three)
#   OUT=<dir>  absolute log folder (default Saved/JetTest); each run logs to $OUT/jets_<rate>.log
# Grep JETTEST in a log for each step; the table shows the summary line.
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/JetTest}"
RATES="${RATES:-30 60 120}"
mkdir -p "$OUT"
for fps in $RATES; do
  log="$OUT/jets_${fps}.log"
  rm -f "$log"
  timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -UseFixedTimeStep -FPS="$fps" -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
    -ExecCmds="ttm.EvaJetTest quit" >/dev/null 2>&1 &
done
wait
for fps in $RATES; do
  log="$OUT/jets_${fps}.log"
  line=$(grep -a "JETTEST \(PASS\|FAIL\)" "$log" 2>/dev/null | tail -1 | sed 's/.*JETTEST //')
  printf "%-4s %s\n" "$fps" "${line:-NO RESULT (see $log)}"
done

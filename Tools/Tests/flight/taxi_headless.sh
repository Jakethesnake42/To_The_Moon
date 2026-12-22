#!/bin/bash
# Headless Earth launch taxi test, physics-netcode (E1): runs ttm.TaxiTest (Source/ToTheMoon/Flight/TaxiTest.cpp) for each
# case at each fixed step rate in its own -game -nullrhi listen-server process on Lvl_CargoRun and prints a table.
# The editor must be CLOSED (the Editor DLLs). Usage:
#   bash Tools/Tests/flight/taxi_headless.sh [cases...]     default: auto drive swerve skip launch launchnow stray uturn tap end90 idle hold incursion grass
#   RATES="30 60 120"  the fixed step rates (default all three)
#   JOBS=3  processes at once
#   OUT=<dir>  where the logs go (default Saved/TaxiTest); each process logs to $OUT/taxi_<case>_<rate>.log
#   EXEC="cmd,cmd"  console commands run before the test
# The table has each LEVERTEST summary line; grep TAXITEST in a log for the once-a-second pose, speed and root lines.
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/TaxiTest}"
JOBS="${JOBS:-3}"
RATES="${RATES:-30 60 120}"
CASES=("$@"); [ ${#CASES[@]} -eq 0 ] && CASES=(auto drive swerve skip launch launchnow stray uturn tap end90 idle hold incursion grass laterotate stall lateauto latehard overrun fast83 fast87 cruise0 paxnow paxtaxi checkfull drycruise drytow)
mkdir -p "$OUT"

run_case() {
  local c="$1" fps="$2"
  local log="$OUT/taxi_${c}_${fps}.log"
  rm -f "$log"
  timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -UseFixedTimeStep -FPS="$fps" -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
    -ExecCmds="${EXEC:+$EXEC,}ttm.TaxiTest $c quit" >/dev/null 2>&1
}

START=$(date +%s)
running=0
for c in "${CASES[@]}"; do
  for fps in $RATES; do
    run_case "$c" "$fps" &
    running=$((running + 1))
    if [ $running -ge "$JOBS" ]; then wait -n; running=$((running - 1)); fi
  done
done
wait
END=$(date +%s)

printf "%-10s %-4s %s\n" CASE HZ RESULT
for c in "${CASES[@]}"; do
  for fps in $RATES; do
    log="$OUT/taxi_${c}_${fps}.log"
    line=$(grep -a "LEVERTEST taxi$c \(PASS\|FAIL\)" "$log" 2>/dev/null | tail -1 | sed 's/.*LEVERTEST [^ ]* //')
    [ -z "$line" ] && line="NO RESULT (see $log)"
    printf "%-10s %-4s %s\n" "$c" "$fps" "$line"
  done
done
echo "wall $((END - START)) s, logs in $OUT"

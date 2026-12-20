#!/bin/bash
# Headless lever (jettison) test, physics-netcode: runs ttm.LeverTest (Source/ToTheMoon/Physics/LeverTest.cpp) for each
# case in its own -game -nullrhi listen-server process (fixed 60 Hz steps, faster than real time) and prints a table.
# The editor must be CLOSED (the build and the Editor DLLs). Usage:
#   bash Tools/Tests/mixed/lever_headless.sh [cases...]     default: a a62 a116 b c d22 d43 d64 dil e f clock clock90 clockr
#     clockdoor canoe canoedoor canoedoor90 canoemid canoeslide carrytuba carrytubalean carrysmall (carry<item> runs
#     ttm.CarryTest <item>)
#   (canoel, the canoe boxed in beside strapped C-01, is a measurement, not in the default set; so is clockhit, the Heavy
#   driven into the lying clock after the shove, until its placement has a clean run of passes)
#   JOBS=3  how many processes at once (default 3)
#   OUT=<dir>  where the logs go (default Saved/LeverTest)
#   EXEC="cmd,cmd"  console commands run before the test (cvars, for tuning experiments)
#   LOGCMDS="LogCargoPhysics Verbose"  also the planned waypoints and what a stuck body touches
#   FPS=30  the fixed step rate (default 60): a slow listen server is 30, a fast one 120
# Each process logs to $OUT/lever_<case>.log; the table has the LEVERTEST summary line of each.
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/LeverTest}"
JOBS="${JOBS:-3}"
CASES=("$@"); [ ${#CASES[@]} -eq 0 ] && CASES=(a a62 a116 b c d22 d43 d64 dil e f clock clock90 clockr clockdoor canoe canoedoor canoedoor90 canoemid canoeslide carrytuba carrytubalean carrysmall)
mkdir -p "$OUT"

run_case() {
  local c="$1" map="/Game/Maps/Test/Lvl_PassengerRun"
  [ "$c" = "f" ] && map="/Game/Maps/Test/Lvl_CargoRun"
  # carry<item>: the headless carry test (Source/ToTheMoon/Physics/CarryTest.cpp), same table
  local cmd="ttm.LeverTest $c"; case "$c" in carry*) cmd="ttm.CarryTest ${c#carry}";; esac
  local log="$OUT/lever_$c.log"
  rm -f "$log"
  timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "$map?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -UseFixedTimeStep -FPS="${FPS:-60}" -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
    -ExecCmds="${EXEC:+$EXEC,}$cmd quit" ${LOGCMDS:+-LogCmds="$LOGCMDS"} >/dev/null 2>&1
  echo "$c exit $?" >> "$OUT/exits.txt"
}

rm -f "$OUT/exits.txt"
START=$(date +%s)
running=0
for c in "${CASES[@]}"; do
  run_case "$c" &
  running=$((running + 1))
  if [ $running -ge "$JOBS" ]; then wait -n; running=$((running - 1)); fi
done
wait
END=$(date +%s)

printf "%-5s %-5s %s\n" CASE RESULT DETAIL
for c in "${CASES[@]}"; do
  log="$OUT/lever_$c.log"
  line=$(grep -a "LEVERTEST $c \(PASS\|FAIL\)" "$log" 2>/dev/null | tail -1 | sed 's/.*LEVERTEST [^ ]* //')
  [ -z "$line" ] && line="NO RESULT (see $log)"
  printf "%-5s %s\n" "$c" "$line"
done
echo "wall $((END - START)) s, logs in $OUT"

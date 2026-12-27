#!/bin/bash
# Headless switch-on S1 hazard pay test, gameplay-coder: ttm.HazardPayTest (Source/ToTheMoon/Payout/HazardPayTest.cpp) on
# -game -nullrhi -unattended listen servers. The editor must be CLOSED (the Editor DLLs).
#   runs   Lvl_CargoRun: a fresh test company (test save slot 3) flies five cargo runs to the Payout statement
#   limit  Lvl_PassengerRun: the Cruise time limit skips a due blowout
# Usage: bash Tools/Tests/payout/hazard_pay_headless.sh [runs] [limit]      (default both, at once)
#   OUT=<dir>   logs (default Saved/HazardPayTest)     FPS=60 (t.MaxFPS)
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/HazardPayTest}"
FPS="${FPS:-60}"
PARTS=("$@"); [ ${#PARTS[@]} -eq 0 ] && PARTS=(runs limit)
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
ARGS=(-game -nullrhi -nosound -unattended -nosplash -NoVerifyGC)
FAIL=0

for c in "${PARTS[@]}"; do
  map="/Game/Maps/Test/Lvl_CargoRun?listen"; [ "$c" = "limit" ] && map="/Game/Maps/Test/Lvl_PassengerRun?listen"
  log="$OUT/hazard_${c}.log"; rm -f "$log"
  timeout 2600 "$EXE" "$ROOT/ToTheMoon.uproject" "$map" "${ARGS[@]}" -log -abslog="$(win "$log")" \
    -ExecCmds="t.MaxFPS $FPS,ttm.HazardPayTest $c quit" >/dev/null 2>&1 &
done
wait

for c in "${PARTS[@]}"; do
  log="$OUT/hazard_${c}.log"
  line=$(grep -a "HAZARDPAYTEST \(PASS\|FAIL\) " "$log" 2>/dev/null | tail -1 | sed 's/.*HAZARDPAYTEST //')
  printf "%-6s %s\n" "$c" "${line:-NO RESULT (see $log)}"
  grep -a "HAZARDPAYTEST FAIL \|woke .* into Cruise\|passed .* into Cruise\|came .* into Cruise" "$log" 2>/dev/null | sed 's/.*HAZARDPAYTEST /    /' | cut -c1-260
  case "$line" in PASS*) ;; *) FAIL=1;; esac
done
ls "$ROOT/Saved/SaveGames/" 2>/dev/null | grep -q "^TTM_Company_1.sav$" && echo "NOTE: Saved/SaveGames/TTM_Company_1.sav exists (the real save; this test only writes TTM_Test_Company_3)"
exit $FAIL

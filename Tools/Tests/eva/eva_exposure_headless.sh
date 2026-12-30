#!/bin/bash
# Headless spacewalk exposure test, gameplay-coder: ttm.EvaExposureTest (Source/ToTheMoon/EVA/EvaExposureTest.cpp) on a
# -game -nullrhi listen host of Lvl_CargoRun: off outside on the ground; on outside in space; off at once on EvaIn, a
# blackout, a restart, a death; none after a servertravel. The company is a test sandbox. The editor must be CLOSED.
#   OUT=<dir> (default Saved/EvaExposureTest)  PORT=7777
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/EvaExposureTest}"; PORT="${PORT:-7777}"
mkdir -p "$OUT"
log="$OUT/eva_exposure.log"; rm -f "$log"
timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -port=$PORT -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" -ExecCmds="t.MaxFPS 60,ttm.EvaExposureTest quit" >/dev/null 2>&1
grep -a "EVAEXPTEST \(ok\|BAD\|PASS\|FAIL\|note\)" "$log" | sed 's/.*EVAEXPTEST /EVAEXPTEST /' | cut -c1-300
grep -aq "EVAEXPTEST PASS" "$log"

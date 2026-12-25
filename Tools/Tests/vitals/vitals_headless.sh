#!/bin/bash
# Headless stage 17 V1 vitals test, gameplay-coder: runs ttm.VitalsTest (Source/ToTheMoon/Vitals/VitalsTest.cpp) on the
# listen host's pawn in a -game -nullrhi process on Lvl_CargoRun: the drain gate, every air space's rates, the suit tank,
# the vitals row, the pilot line's tank steps, the locker prompts and refill, the resets.
# The editor must be CLOSED (needs the Editor target built). OUT=<dir> sets the log folder (default Saved/VitalsTest).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/VitalsTest}"
mkdir -p "$OUT"
log="$OUT/vitals.log"
rm -f "$log"
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="ttm.VitalsTest quit" >/dev/null 2>&1
grep -a "VITALSTEST" "$log" | sed 's/.*VITALSTEST /VITALSTEST /'
grep -aq "VITALSTEST PASS" "$log"

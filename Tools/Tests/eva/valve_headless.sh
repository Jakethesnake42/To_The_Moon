#!/bin/bash
# Headless F6e-2 JET TOP-UP valve test, gameplay-coder: runs ttm.EvaValveTest (Source/ToTheMoon/EVA/EvaJetTopUpValve.cpp)
# on the listen host's pawn in a -game -nullrhi process on Lvl_CargoRun: suit on, tank empty, a spawned valve held through
# its own Use calls. Wants about 50 % at 3 s, full and the hold ended at about 6 s, and refused 3 m outside the rear door.
# The editor must be CLOSED (needs the Editor target built). OUT=<dir> sets the log folder (default Saved/ValveTest).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/ValveTest}"
mkdir -p "$OUT"
log="$OUT/valve.log"
rm -f "$log"
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="ttm.EvaValveTest quit" >/dev/null 2>&1
grep -a "VALVETEST" "$log" | sed 's/.*VALVETEST /VALVETEST /'
grep -aq "VALVETEST PASS" "$log"

#!/bin/bash
# Headless F6e-3 suit part yaw test, gameplay-coder: runs ttm.EvaSuitYawTest (Source/ToTheMoon/EVA/EvaSuitYawTest.cpp)
# on the listen host's pawn in a -game -nullrhi process on Lvl_CargoRun: suit on, then 3 s of each suit part's yaw against
# the actor's (and its socket and bone). Wants the backpack within 3 deg of the actor.
# The editor must be CLOSED (needs the Editor target built). OUT=<dir> sets the log folder (default Saved/SuitYawTest).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/SuitYawTest}"
mkdir -p "$OUT"
log="$OUT/suityaw.log"
rm -f "$log"
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="ttm.EvaSuitYawTest quit" >/dev/null 2>&1
grep -a "SUITYAW" "$log" | sed 's/.*SUITYAW /SUITYAW /'
grep -aq "SUITYAW PASS" "$log"

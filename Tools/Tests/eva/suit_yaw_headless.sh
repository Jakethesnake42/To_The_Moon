#!/bin/bash
# Headless F6e-3 suit part yaw test, gameplay-coder: runs ttm.EvaSuitYawTest (Source/ToTheMoon/EVA/EvaSuitYawTest.cpp)
# on the listen host's pawn in a -game -RenderOffscreen process on Lvl_CargoRun (Niagara needs a renderer to spawn; no window): suit on, then 3 s of each suit part's yaw against
# the actor's, standing then walking. Wants every jet plume within 3 deg of its design direction (actor frame).
# The editor must be CLOSED (needs the Editor target built). OUT=<dir> sets the log folder (default Saved/SuitYawTest).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/SuitYawTest}"
mkdir -p "$OUT"
log="$OUT/suityaw.log"
rm -f "$log"
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -RenderOffscreen -ResX=640 -ResY=360 -nosound -unattended -nosplash -NoVerifyGC \
  -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="ttm.EvaSuitYawTest quit" >/dev/null 2>&1
grep -a "SUITYAW" "$log" | sed 's/.*SUITYAW /SUITYAW /'
grep -aq "SUITYAW PASS" "$log"

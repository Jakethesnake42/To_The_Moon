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
# Every real company slot (TTM_Company_<n>.sav; the test saves are TTM_Test_Company_<n>): size and time, and none added
real_saves() { local f s=""; for f in "$ROOT"/Saved/SaveGames/TTM_Company_*.sav; do [ -e "$f" ] && s="$s $(basename "$f"):$(stat -c '%s:%Y' "$f")"; done; echo "${s:- none}"; }
real_before=$(real_saves)
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="ttm.VitalsTest quit" >/dev/null 2>&1
grep -a "VITALSTEST" "$log" | sed 's/.*VITALSTEST /VITALSTEST /'
# The real company save must be untouched (-unattended uses TTM_Test_Company_<n>)
real_after=$(real_saves)
if [ "$real_before" != "$real_after" ]; then echo "REALSAVE BAD the real company saves changed ($real_before ->$real_after)"; exit 1; fi
echo "REALSAVE ok every TTM_Company_<n>.sav unchanged ($real_after )"
grep -aq "VITALSTEST PASS" "$log"

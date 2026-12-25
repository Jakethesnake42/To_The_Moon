#!/bin/bash
# Headless R2 review check, gameplay-coder: runs ttm.HangarRosterTest (Source/ToTheMoon/Passengers/HangarRosterTest.cpp)
# on the listen host in a -game -nullrhi process, on Lvl_CargoRun (the Hangar) and Lvl_PassengerRun: Passenger and Mixed
# runs into the Hangar spawn the roster and roll the stowaway once, when the gate opens; without the Hangar, once at the
# start. ttm.Stowaway.ForceRoll 1 during the run.
# The editor must be CLOSED (needs the Editor target built). OUT=<dir> sets the log folder (default Saved/HangarRosterTest).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/HangarRosterTest}"
mkdir -p "$OUT"
# Every real company slot (TTM_Company_<n>.sav; the test saves are TTM_Test_Company_<n>): size and time, and none added
real_saves() { local f s=""; for f in "$ROOT"/Saved/SaveGames/TTM_Company_*.sav; do [ -e "$f" ] && s="$s $(basename "$f"):$(stat -c '%s:%Y' "$f")"; done; echo "${s:- none}"; }
real_before=$(real_saves)
fails=0
for map in Lvl_CargoRun Lvl_PassengerRun; do
  log="$OUT/$map.log"
  rm -f "$log"
  timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/$map?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
    -ExecCmds="ttm.HangarRosterTest quit" >/dev/null 2>&1
  echo "== $map"
  grep -a "HANGARROSTERTEST\|\[Stowaway\] Run roll" "$log" | sed 's/.*HANGARROSTERTEST /HANGARROSTERTEST /; s/.*\[Stowaway\]/  [Stowaway]/'
  grep -aq "HANGARROSTERTEST PASS" "$log" || fails=$((fails + 1))
done
real_after=$(real_saves)
if [ "$real_before" != "$real_after" ]; then echo "REALSAVE BAD the real company saves changed ($real_before ->$real_after)"; exit 1; fi
echo "REALSAVE ok every TTM_Company_<n>.sav unchanged ($real_after )"
[ $fails -eq 0 ]

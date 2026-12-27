#!/bin/bash
# Headless suit-breath check, gameplay-coder (switch-on S2): ttm.SuitBreathTest (Source/ToTheMoon/Vitals/SuitBreathTest.cpp)
# on the listen host's pawn in a -game -nullrhi process on Lvl_CargoRun: the breath choice on made-up views, then live
# (EvaOut with a full tank, the tank at 15 %, an empty tank with Air at 100, then
# at 20, EvaIn). The editor must be CLOSED (the Editor DLLs).
# Real time (no -UseFixedTimeStep): the short-of-air state lasts well under a second of game time. OUT=<dir> sets the log
# folder (default Saved/SuitBreathTest).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/SuitBreathTest}"
mkdir -p "$OUT"
log="$OUT/suit_breath.log"
rm -f "$log"
real_saves() { local f s=""; for f in "$ROOT"/Saved/SaveGames/TTM_Company_*.sav; do [ -e "$f" ] && s="$s $(basename "$f"):$(stat -c '%s:%Y' "$f")"; done; echo "${s:- none}"; }
real_before=$(real_saves)
timeout 300 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="t.MaxFPS 60,ttm.SuitBreathTest quit" >/dev/null 2>&1
grep -a "SUITBREATHTEST" "$log" | sed 's/.*SUITBREATHTEST /SUITBREATHTEST /'
real_after=$(real_saves)
if [ "$real_before" != "$real_after" ]; then echo "REALSAVE BAD the real company saves changed ($real_before ->$real_after)"; exit 1; fi
echo "REALSAVE ok every TTM_Company_<n>.sav unchanged ($real_after )"
grep -aq "SUITBREATHTEST PASS" "$log"

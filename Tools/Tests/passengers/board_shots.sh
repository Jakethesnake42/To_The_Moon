#!/bin/bash
# Rendered departure board check, gameplay-coder (R3 editor round: the front text must read in the gate deck's shade).
# Runs ttm.BoardShots (Source/ToTheMoon/Passengers/BoardShotTest.cpp) in a -game -RenderOffscreen process with the real
# RHI on Lvl_PassengerRun: the terminal side at 2.4 m and 6 m, in the Hangar and while boarding, into
# Saved/Shots/RewardR3/board_*.png; then samples each shot with Tools/Tests/passengers/board_sample.py.
# -unattended: the test company saves (TTM_Test_Company_<n>); the real ones must be untouched.
# The editor must be CLOSED (needs the Editor target built). OUT=<dir> sets the log folder (default Saved/BoardShots).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/BoardShots}"
mkdir -p "$OUT" "$ROOT/Saved/Shots/RewardR3"
real_saves() { local f s=""; for f in "$ROOT"/Saved/SaveGames/TTM_Company_*.sav; do [ -e "$f" ] && s="$s $(basename "$f"):$(stat -c '%s:%Y' "$f")"; done; echo "${s:- none}"; }
real_before=$(real_saves)
log="$OUT/board_shots.log"
rm -f "$log" "$ROOT"/Saved/Shots/RewardR3/board_{hangar,boarding}_*.png
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_PassengerRun?listen" -game -RenderOffscreen -ResX=1280 -ResY=720 -windowed \
  -nosound -unattended -nosplash -NoVerifyGC -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="ttm.BoardShots quit" >/dev/null 2>&1
echo "exit $?"
grep -a "BOARDSHOTS\|LogRHI: Display: Initialized\|RHI.*selected\|Board\] .* text material" "$log" | sed 's/^\[[^]]*\]\[[^]]*\]//' | head -60
python "$ROOT/Tools/Tests/passengers/board_sample.py" "$ROOT"/Saved/Shots/RewardR3/board_{hangar,boarding}_*.png
real_after=$(real_saves)
if [ "$real_before" != "$real_after" ]; then echo "REALSAVE BAD the real company saves changed ($real_before ->$real_after)"; exit 1; fi
echo "REALSAVE ok every TTM_Company_<n>.sav unchanged ($real_after )"

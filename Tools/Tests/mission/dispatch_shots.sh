#!/bin/bash
# Rendered Dispatch Console check, gameplay-coder (switch-on S3): ttm.DispatchShots (Source/ToTheMoon/Mission/DispatchShotTest.cpp)
# in a -game -RenderOffscreen process with the real RHI on Lvl_PassengerRun. Shots in Saved/Shots/S3/dispatch_*.png:
# the console, each card and the keys from the side on FREIGHT (record 1/0: COMBO taped) and on COMBO (record 3/1),
# a card mid-flip, the departure board. Look at them: no mirrored or upside-down card, readable text, the chosen key down.
# Card greys: python Tools/Tests/mission/dispatch_greys.py. Brightness tuning without a rebuild:
#   PRE_CMDS='ttm.DispatchBrightness 1.7 0.88 0.6' bash Tools/Tests/mission/dispatch_shots.sh
# -unattended and the test sandbox: the real company saves must be untouched. The editor must be CLOSED.
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/DispatchShots}"
mkdir -p "$OUT" "$ROOT/Saved/Shots/S3"
real_saves() { local f s=""; for f in "$ROOT"/Saved/SaveGames/TTM_Company_*.sav; do [ -e "$f" ] && s="$s $(basename "$f"):$(stat -c '%s:%Y' "$f")"; done; echo "${s:- none}"; }
real_before=$(real_saves)
log="$OUT/dispatch_shots.log"
rm -f "$log" "$ROOT"/Saved/Shots/S3/dispatch_*.png
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_PassengerRun?listen" -game -RenderOffscreen -ResX=1280 -ResY=720 -windowed \
  -nosound -unattended -nosplash -NoVerifyGC -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="${PRE_CMDS:+$PRE_CMDS, }ttm.DispatchShots quit" >/dev/null 2>&1
echo "exit $?"
grep -a "DISPATCHSHOTS\|\[Dispatch\]" "$log" | sed 's/^\[[^]]*\]\[[^]]*\]//' | cut -c1-260 | head -80
ls "$ROOT"/Saved/Shots/S3/dispatch_*.png 2>/dev/null
real_after=$(real_saves)
if [ "$real_before" != "$real_after" ]; then echo "REALSAVE BAD the real company saves changed ($real_before ->$real_after)"; exit 1; fi
echo "REALSAVE ok every TTM_Company_<n>.sav unchanged ($real_after )"

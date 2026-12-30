#!/bin/bash
# Rendered HUD check for the seated Rock-Buster gunner, gameplay-coder: ttm.PillboxTest hudshots in a -game -RenderOffscreen
# process with the real RHI, at 1920x1080 and 649x540 (RES="WxH ..." to change). The test checks the ROCK-BUSTER panel
# stays in the left 26 % and the vitals row in the right 26 % of the width (the band repeater spans the middle), and from
# 1280 wide left of the repeater's projected left end, in each state (SAFE with the keys, then ARMED, HEAT, OVERHEATED
# in space via PillboxHeat), with
# the repeater forced lit (ttm.Pillbox.TestRepeaterLamps) and two vitals alarms. Shots: Saved/Shots/P1/pb_hud_<W>x<H>_<state>.png.
# The editor must be CLOSED.
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/PillboxTest}"
MAP="${MAP:-/Game/Maps/Test/Lvl_CargoRun}"
RES="${RES:-1920x1080 1280x720 649x540}"
mkdir -p "$OUT" "$ROOT/Saved/Shots/P1"
FAIL=0
for res in $RES; do
  w="${res%x*}"; h="${res#*x}"
  log="$OUT/pillbox_hudshots_$res.log"; rm -f "$log" "$ROOT/Saved/Shots/P1/pb_hud_${res}"_*.png
  timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" -game -RenderOffscreen -ResX=$w -ResY=$h -windowed \
    -nosound -unattended -nosplash -NoVerifyGC -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
    -ExecCmds="ttm.PillboxTest hudshots quit" >/dev/null 2>&1
  line=$(grep -a "PILLBOXTEST \(PASS\|FAIL\) " "$log" 2>/dev/null | tail -1 | sed 's/.*PILLBOXTEST //')
  printf "%-10s %s\n" "$res" "${line:-NO RESULT (see $log)}"
  grep -a "PILLBOXTEST \(ok\|BAD\) .*hudshots" "$log" | sed 's/.*PILLBOXTEST /    /' | cut -c1-260
  case "$line" in PASS*) ;; *) FAIL=1;; esac
  ls "$ROOT/Saved/Shots/P1/pb_hud_${res}"_*.png 2>/dev/null | sed 's/^/    /' || echo "    no shot"
done
exit $FAIL

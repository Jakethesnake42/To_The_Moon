#!/bin/bash
# Stage 17 V2 PIE helpers (editor-operator). Sources v1_lib.sh (bridge, py, pie, capl, f6e chain) and adds the v2 module.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v1_lib.sh
SH2=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals2; mkdir -p $SH2
loadv2() { $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals'); import importlib, v2; importlib.reload(v2); v2.grab()"; sleep 0.5; grep -a "\[V2\] grab" $LOG | tail -1 | cut -c60-300; }
v2py() { $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals'); import v2; $1"; }
cap2() { capl "$1" >/dev/null; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $SH2/; echo "SHOT $1"; }
# vl <mark>: the vitals, crew body, carry and canister lines since the mark
vl() { tail -n +$1 $LOG | grep -a "\[Vitals\]\|\[CrewBody\]\|anister\|\[Rack\]\|SpareAir" | grep -av "Bridge\|requested by" | cut -c12-24,40-260; }
# v2go [Passenger|Cargo]: load the map, 2P PIE, blowout roll off, a manual run in Flight, the HUD clutter off, names to
# $SH2/names.sh (C= client, H= host); source that file in later steps
v2go() {
  local run=${1:-Passenger}
  $B "@py|import unreal; unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level('/Game/Maps/Test/Lvl_${run}Run')"; sleep 6
  pie ${NP:-2}; loadf6e3; $B "server|EventBlowoutRoll off"; RUN=$run lmanual | tail -1
  $B "server|NextStep off" "client|NextStep off" "client2|NextStep off" "server|MissionHUD" "client|MissionHUD" "client2|MissionHUD" "server|EventBlowoutRoll off"
  loadv2 >/dev/null
  local l=$(grep -a "\[V2\] grab" $LOG | tail -1)
  echo "H=$(echo "$l" | grep -o 'host [^ ]*' | cut -d' ' -f2); C=$(echo "$l" | grep -o 'client [^ ]*' | cut -d' ' -f2)" > $SH2/names.sh; cat $SH2/names.sh
}
# rend [Server|Client 1]: one PrintWindow of that PIE window so its camera view point catches up with a scripted look_at
# (an unfocused PIE window's camera only updates when it renders; aimed presses read the camera, not the control rotation)
rend() { powershell -NoProfile -ExecutionPolicy Bypass -File "C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/burst_capture.ps1" -OutDir "C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals2/rend" -Prefix r -Count 1 -Match "${1:-Server}" >/dev/null; }
# lift [who] [body-aim-from]: aim at the client body, render, press RMB 0.3 s; retry up to 4 times until "lifts" is logged
# (scripted RMB presses in an unfocused PIE window miss about half the time)
lift() { local who=${1:-server} m=$(mark) i; for i in 1 2 3 4; do v2py "v2.look_body('$who')"; sleep 0.2; rend ${2:-Server}; py "d.key('$who','RightMouseButton',0.3)"; sleep 0.7; if tail -n +$m $LOG | grep -aq "lifts .* over the shoulder"; then echo "LIFT ok on try $i"; return 0; fi; done; echo "LIFT failed 4 tries: $(tail -n +$m $LOG | grep -a "can't lift" | tail -1 | cut -c40-200)"; return 1; }
# tapkey <who> <key> <secs> <logpattern>: press until the pattern shows (up to 4 tries)
tapkey() { local m=$(mark) i; for i in 1 2 3 4; do py "d.key('$1','$2',$3)"; sleep $(python -c "print($3+0.6)"); if tail -n +$m $LOG | grep -aq "$4"; then echo "KEY $2 ok on try $i"; return 0; fi; done; echo "KEY $2 no '$4' after 4 tries"; return 1; }

#!/bin/bash
# R2 recheck item 7: sprint kills and how the body comes to rest, both machines (r2c_falls.py). Source after r2c_lib.sh,
# PIE 2P on Lvl_CargoRun. Run rfnames first (sets HB/HN host body/name, CB/CN client body/name).
RF="import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward'); import r2c_falls as rf"
rfpy() { $B "@py|import cargo_driver as d; $RF; $1"; }
rfnames() { $B "server|Revive ${HN:-x}" "server|Revive ${CN:-x}"; sleep 2.5; local M=$(mark); rfpy "import importlib; importlib.reload(rf); rf.names()"; sleep 0.6; local L=$(tail -n +$M $LOG | grep -a "\[RF\] NAMES" | grep -v Bridge | tail -1 | sed 's/.*NAMES //')
  set -- $L; HB=$2; HN=$3; CB=$5; CN=$6; echo "host $HB $HN | client $CB $CN"; }
# rfall <tag> <host|client> <x> <y0> <runT>: the runner sprints +y from (x,y0), Kill after runT s, watch 4 s, shots at ~1.6 s
rfall() {
  local tag=$1 who=$2 x=$3 y0=$4 rt=$5 run obs body name ox
  if [ "$who" = host ]; then run=server; obs=client; body=$HB; name=$HN; else run=client; obs=server; body=$CB; name=$CN; fi
  ox=$(( x > 0 ? x - 140 : x + 140 ))
  $B "server|Revive $HN" "server|Revive $CN"; sleep 2.5
  py "d._lookers.clear(); d.teleport('$run',$x,$y0,90); d.teleport('$obs',$ox,$y0+${OBSDY:-850},-90)"; sleep 1.5
  py "d.set_view('$run',0,90); d.look_at('$obs',($x,$y0+400,60),keep=True)"; sleep 0.4
  py "d.key('$run','LeftShift',2.5); d.key('$run','W',2.5)"; sleep $rt
  local M=$(mark); rfpy "rf.watch('$tag','$body',4.0)"; $B "server|Kill $name"; sleep 0.35
  rfpy "b=rf._body('server','$body'); q=b.get_editor_property('mesh').get_socket_location('pelvis'); d._lookers.clear(); d.look_at('$obs',(q.x,q.y,q.z-20),keep=True)"
  sleep 0.9; r2c f_$tag > /dev/null; sleep 2.8
  tail -n +$M $LOG | grep -a "\[RF\] \(SUM\|FLIP\|SHOVE\)\|POSE .* t=1.5" | grep -v Bridge | sed 's/.*\[RF\] //'
  py "d._lookers.clear()"
}

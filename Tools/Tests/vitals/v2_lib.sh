#!/bin/bash
# Stage 17 V2 PIE helpers (editor-operator). Sources v1_lib.sh (bridge, py, pie, capl, f6e chain) and adds the v2 module.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v1_lib.sh
SH2=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals2; mkdir -p $SH2
loadv2() { $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals'); import importlib, v2; importlib.reload(v2); v2.grab()"; sleep 0.5; grep -a "\[V2\] grab" $LOG | tail -1 | cut -c60-300; }
v2py() { $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals'); import v2; $1"; }
cap2() { capl "$1" >/dev/null; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $SH2/; echo "SHOT $1"; }
# vl <mark>: the vitals, crew body, carry and canister lines since the mark
vl() { tail -n +$1 $LOG | grep -a "\[Vitals\]\|\[CrewBody\]\|anister\|\[Rack\]\|SpareAir" | grep -av "Bridge\|requested by" | cut -c12-24,40-260; }

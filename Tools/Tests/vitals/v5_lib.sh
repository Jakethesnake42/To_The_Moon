#!/bin/bash
# Stage 17 V5 editor round helpers (source me, after a v2go). Shots go to Saved/Shots/Vitals5.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v3_lib.sh
V5S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals5; mkdir -p $V5S
V5="import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests'); sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals'); import importlib, v5; importlib.reload(v5); import cargo_driver as d, pf_driver as p"
v5py() { $B "@py|$V5; $1"; }
# cap5 <name>: both PIE windows to $V5S (<name>_server, _client1, _both)
cap5() { capl "$1" >/dev/null; sleep 0.3; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $V5S/; echo "SHOT $1"; }
# fx <machine> <args>: VitalsFX on that machine, prints the state line
fx() { local m=$(mark); $B "$1|VitalsFX ${2}"; sleep 0.6; tail -n +$m $LOG | grep -a "VitalsFX:\|VitalsFx: tracked" | grep -av Bridge | cut -c40-260 | tail -2; }

# R2: capture both PIE windows into Saved/Shots/RewardR2 (r2cap <name>)
R2S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/RewardR2
r2cap() { mkdir -p $R2S; capl "$1" > /dev/null; sleep 0.3; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $R2S/ 2>/dev/null; echo "SHOT $1"; }
# R2 helpers: r2py "<code>" has d, p and r2
r2py() { $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests'); sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward'); import importlib, cargo_driver as d, pf_driver as p, r2; importlib.reload(r2); $1"; }

#!/bin/bash
# Stage 8 test helpers (source after blowout/s11_lib.sh): s8 / s12 on the bridge path, cap8 copies shots to Saved/Shots/Stage8.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh >/dev/null 2>&1
$B "@py|import sys; [sys.path.insert(0, p) for p in ('C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8', 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage12', 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs') if p not in sys.path]; import importlib, s8; importlib.reload(s8)" >/dev/null
P="import cargo_driver as d, pf_driver as p, f5, f6, lt, f7a, s13, s13_nav, px, s11, s8"
S8SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Stage8; mkdir -p $S8SHOTS
cap8() { capl "$1" >/dev/null; for t in server client1 both; do cp "/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/${1}_$t.png" "$S8SHOTS/" 2>/dev/null; done; echo "SHOT $1"; }

#!/bin/bash
# F6e-3 test lib: f6e2_lib plus f6e3 (nozzles and sounds per machine). f6e3l <tag>: the [F6E3] lines with that tag.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e2_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f2, f5, f6, lt, f6b, f6e, f6e2, f6e3"
loadf6e3() { loadf6e2; $B "@py|import importlib, f6e3; importlib.reload(f6e3)"; sleep 0.5; }
f6e3l() { grep -a "\[F6E3\] $1 " $LOG | sed 's/.*\[F6E3\] //' | cut -c1-330; }
SH3=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F6e3; mkdir -p $SH3
cap3() { capl "$1" >/dev/null; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $SH3/; echo "SHOT $1"; }

#!/bin/bash
# Shared helpers for the stage 7d passenger tests (source me).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
B=$S/bridge_send.sh
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import cargo_driver as d, pf_driver as p, px"
loadpx() { $B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('preflight','arrival','passengers')]; import importlib, cargo_driver as d; importlib.reload(d); d.install(); import pf_driver as p; importlib.reload(p); import px; importlib.reload(px)"; sleep 0.5; }
mark() { wc -l < $LOG; }
since() { tail -n +$1 $LOG | grep -a "$2" | cut -c1-260; }
corr() { tail -n +$1 $LOG | grep -a -c 'Error for'; }
py() { $B "@py|$P; $1"; }

#!/bin/bash
# Shared helpers for the F1 flight deck tests (source me).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
B=$S/bridge_send.sh
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import cargo_driver as d, pf_driver as p, f1"
loadf1() { $B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('preflight','arrival','passengers','flight')]; import importlib, cargo_driver as d; importlib.reload(d); d.install(); import pf_driver as p; importlib.reload(p); import f1; importlib.reload(f1)"; sleep 0.6; }
mark() { wc -l < $LOG; }
since() { tail -n +$1 $LOG | grep -a "$2" | cut -c1-260; }
corr() { tail -n +$1 $LOG | grep -a -c 'Error for'; }
py() { $B "@py|$P; $1"; }
waitlog() { local n=$1 pat=$2 t=${3:-120}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -a -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }

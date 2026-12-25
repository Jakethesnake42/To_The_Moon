#!/bin/bash
# F6e-2 test lib: f6e_lib plus f6e2 (the valve, the use trace, per-frame traces).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f2, f5, f6, lt, f6b, f6e, f6e2"
loadf6e2() { loadf6e; $B "@py|import importlib, f6e2; importlib.reload(f6e2)"; sleep 0.5; }
# st <machine>: the client's own EvaStatus suit line (jets, hold, move)
st() { local m=$(mark); $B "${1:-client}|EvaStatus"; sleep 0.6; tail -n +$m $LOG | grep -a "jets [0-9]\|jets EMPTY\|jets 0" | grep -av Bridge | head -2 | sed 's/.*Display: //' | cut -c1-260; }

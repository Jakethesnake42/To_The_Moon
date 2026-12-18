#!/bin/bash
# F6b outside-job test helpers (source me). Builds on layout/lt_lib.sh (lcruise, lmanual, capl, llog). f6b.py: job points,
# walker spots, tool tracks. Shots: Saved/Shots/ShipLayout/tests/<name>_{server,client1,both}.png (capl); copy the good ones
# to Saved/Shots/F6b/.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f2, f5, f6, lt, f6b"
loadf6b() { loadlt; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva'); import importlib, f6b; importlib.reload(f6b)"; sleep 0.5; }
# jlog <mark>: the outside-job lines since the mark
jlog() { tail -n +$1 $LOG | grep -a "\[EVA\]\|\[F6B\]\|\[Ship\]\|\[PA\]\|PA:\|Damage\]\|FIXED\|Lanyard\|lanyard\|Plate\|plate\|Dish\|dish\|Junk\|junk\|Pod\|refused\|Refused\|Error for" | grep -av "Bridge\]" | cut -c30-330; }
# evs: EvaStatus server, the job lines
evs() { local m=$(mark); $B "server|EvaStatus server"; sleep 0.8; tail -n +$m $LOG | grep -a "LogEVA\|LogMission: Display" | grep -av "Bridge" | cut -c40-330; }

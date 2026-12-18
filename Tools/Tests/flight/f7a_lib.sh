#!/bin/bash
# F7a "damage changes flying" test helpers (source me). Builds on dock/f7_lib.sh (lcruise, capl, waitlog, since, py, snd).
# f7a.py: fly-damage tracks, loose bodies, lamps, events, the seated yoke hold. Shots via capl go to
# Saved/Shots/ShipLayout/tests; copy the good ones to Saved/Shots/F7a/.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock/f7_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f2, f5, f6, lt, f6b, f7, f7a, f6d"
loadf7a() { loadf7; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight'); import importlib, f7a; importlib.reload(f7a)"; sleep 0.5; }
# fdl <mark>: the fly-damage lines since the mark
fdl() { tail -n +$1 $LOG | grep -a "\[FlyDamage\]\|\[F7A\]\|ShipDamage: \|\[Damage\]\|\[PA\]\|Late\|late fee\|behind\|Cruise\|Error for" | grep -av "Bridge\]" | cut -c30-330; }
# nfd [server]: NavFlyDamage on the server, the lines
nfd() { local m=$(mark); $B "server|NavFlyDamage ${1:-server}"; sleep 0.7; tail -n +$m $LOG | grep -av "Bridge" | grep -a "FlyDamage\|pull\|cap\|cough\|Fly " | cut -c40-330; }
# ns <server|client>: NavStatus on that machine (incl. the cough feedback line)
ns() { local m=$(mark); $B "${1:-server}|NavStatus"; sleep 0.7; tail -n +$m $LOG | grep -av "Bridge" | grep -a "LogMission: Display" | cut -c40-330; }

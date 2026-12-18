#!/bin/bash
# F7 docking test helpers (source me). Builds on eva/f6b_lib.sh (lcruise, capl, waitlog, since, py). f7.py: the station,
# nav state tracks. Shots via capl go to Saved/Shots/ShipLayout/tests; copy the good ones to Saved/Shots/F7/.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f2, f5, f6, lt, f6b, f7"
loadf7() { loadf6b; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock'); import importlib, f7; importlib.reload(f7)"; sleep 0.5; }
# dlog <mark>: the docking lines since the mark
dlog() { tail -n +$1 $LOG | grep -a "\[Dock\]\|Dock\|\[F7T\]\|BERTH\|WAVE\|Arrival\|\[PA\]\|PA:\|Strike\|strike\|Latch\|latch\|clunk\|Clunk\|Exterior:\|Phase\|Hit\|Damage\]\|TOWED\|Tug\|Error for" | grep -av "Bridge\]" | cut -c30-330; }
# ds [server|client]: DockStatus on that machine, the docking lines
ds() { local m=$(mark); $B "${1:-server}|DockStatus"; sleep 0.8; tail -n +$m $LOG | grep -av "Bridge" | grep -a "Dock\|dock" | cut -c40-330; }
# tds: physics' server status
tds() { local m=$(mark); $B "server|ttm.Dock status"; sleep 0.6; tail -n +$m $LOG | grep -a "\[Dock\]" | cut -c40-330; }
# dcruise: a fresh cargo mission in Cruise (lcruise; NavField off unless FIELD=...)
dcruise() { lcruise; }
# toarrive <mark>: wait for Docking (the arrival distance)
toarrive() { waitlog $1 "Arrival distance reached" ${2:-200}; }
# snd [server|client] [tag]: dump that machine's active sounds (au.DumpActiveSounds), print the count and the SFX names
snd() { local m=$(mark); $B "${1:-client}|au.DumpActiveSounds"; sleep 0.6; echo "SND ${2:-} ${1:-client}: $(tail -n +$m $LOG | grep -a "Active Sound Count" | tail -1 | sed 's/.*Count: //') active: $(tail -n +$m $LOG | grep -ao "SFX_[A-Za-z0-9_]*\|S_[A-Za-z0-9_]*\|SC_[A-Za-z0-9_]*" | sort | uniq -c | tr '\n' ' ')"; }

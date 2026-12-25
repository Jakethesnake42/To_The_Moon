#!/bin/bash
# Stage 17 V1 PIE helpers (editor-operator). Sources the EVA chain (bridge $B, py, mark, pie, stoppie, lmanual, ej).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e3_lib.sh
V=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals
SHV=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals; mkdir -p $SHV
capv() { capl "$1" >/dev/null; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $SHV/; echo "SHOT $1"; }
# vit <machine> [args]: run "Vitals [args]" as that machine and print the reply lines
vit() { local m=$(mark); $B "${1:-client}|Vitals ${2:-}"; sleep 0.8; tail -n +$m $LOG | grep -av "Bridge" | grep -a "Vitals\|Air \|tank" | cut -c40-330 | head -${3:-4}; }
# vcmd <machine> <command...>: run a debug command and print its reply
vcmd() { local w=$1; shift; local m=$(mark); $B "$w|$*"; sleep 0.8; tail -n +$m $LOG | grep -av "Bridge" | grep -a "$1\|refused\|usage" | cut -c40-300 | head -4; }
# burst <prefix> <count> <interval ms> [window match]: timed captures of one PIE window
burst() { powershell -NoProfile -ExecutionPolicy Bypass -File "C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/burst_capture.ps1" -OutDir "C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals/burst" -Prefix "$1" -Count ${2:-10} -IntervalMs ${3:-500} -Match "${4:-Client 1}" | tr -d '\r'; }

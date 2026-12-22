#!/bin/bash
# F6e-1 Gibby Jets test helpers (source me). Builds on f6b_lib.sh (lt_lib: lcruise/lmanual/capl; eva_lib: es/elog;
# f1_lib: corr = '*** Server: Error for' lines since a mark, so p.NetShowCorrections 1 must be on). f6e.py: track().
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f2, f5, f6, lt, f6b, f6e"
loadf6e() { loadf6b; $B "@py|import importlib, f6e; importlib.reload(f6e)"; sleep 0.5; }
# ej: EvaStatus on a machine, the jets lines only
ej() { local m=$(mark); $B "${1:-client}|EvaStatus ${2:-}"; sleep 0.8; tail -n +$m $LOG | grep -av "Bridge" | grep -a -i "jets\|hold\|tank\|thrust" | cut -c40-300; }
# trk <tag>: the summary line of a f6e.track
trk() { grep -a "\[F6E\] $1 TRACK end" $LOG | tail -1 | sed 's/.*TRACK end: //'; }
SHE=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F6e; mkdir -p $SHE
cape() { capl "$1" >/dev/null; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $SHE/; echo "SHOT $1"; }
pie() {
  ( cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
  python mcp_call.py tool ConfigSettingsToolset.ConfigSettingsToolset SetSectionProperties "{\"containerName\":\"Editor\",\"categoryName\":\"LevelEditor\",\"sectionName\":\"PlayIn\",\"propertiesJson\":\"{\\\"PlayNetMode\\\":\\\"PIE_ListenServer\\\",\\\"PlayNumberOfClients\\\":$1,\\\"NewWindowWidth\\\":960,\\\"NewWindowHeight\\\":540}\"}" >/dev/null
  python mcp_call.py tool ConfigSettingsToolset.ConfigSettingsToolset SetSectionProperties '{"containerName":"Editor","categoryName":"General","sectionName":"EditorPerformanceSettings","propertiesJson":"{\"bThrottleCPUWhenNotForeground\":false}"}' >/dev/null
  python mcp_call.py tool EditorToolset.EditorAppToolset StartPIE '{"options":{"bSimulate":false,"playMode":"PlayMode_InEditorFloating","warmupSeconds":3}}' >/dev/null )
  sleep 16; echo "PIE $1 started"
}
stoppie() { ( cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; python mcp_call.py tool EditorToolset.EditorAppToolset StopPIE '{}' >/dev/null ); sleep 5; }
# cc <from> [<to>]: real corrections the client received (its 'Client: Error for' lines with a non-zero size; the 0.000
# lines that follow are the acks), between two log marks
cc() { local a=$1 b=${2:-$(mark)}; sed -n "${a},${b}p" $LOG | grep -a 'Client: Error for' | sed 's/.* is \([0-9.]*\) .*/\1/' | awk '$1>0.05{n++} END{print n+0}'; }
ccl() { local a=$1 b=${2:-$(mark)}; sed -n "${a},${b}p" $LOG | grep -a 'Client: Error for' | sed 's/.*Time=\([0-9.]*\) is \([0-9.]*\).*/\2/' | awk '$1>0.05{printf "%.1fcm ", $1}'; }

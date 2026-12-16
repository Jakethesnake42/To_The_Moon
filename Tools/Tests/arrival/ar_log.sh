#!/bin/bash
# Stage 4 log filter: game log lines (arrival, delivery, mission, preflight, cargo, physics, [AR]/[PF] drivers) after
# line $1 of the editor log, or the last $2 lines. "ar_log.sh mark" prints the current line count.
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
if [ "$1" == "mark" ]; then wc -l < $LOG; exit; fi
tail -n +${1:-1} $LOG | grep -E "LogArrival|LogPreflight|LogMission|LogShipMotion|LogCargo|\[AR\]|\[PF\]|\[Move\]|Error|Ensure" | grep -v "LogModelContextProtocol\|Bridge\] .* <- @py" | sed -E 's/^\[[0-9.:-]+\]\[ *[0-9]+\]//' | tail -n ${2:-400}

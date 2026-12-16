#!/bin/bash
# Print game log lines (preflight, mission, ship motion, cargo, [PF] driver) after line $1 of the editor log, or the last $2 lines.
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
if [ "$1" == "mark" ]; then wc -l < $LOG; exit; fi
tail -n +${1:-1} $LOG | grep -E "LogPreflight|LogMission|LogShipMotion|LogCargo|\[PF\]|Error|Ensure|Warning: .*(Preflight|Launch|Ship)" | grep -v "LogModelContextProtocol\|Bridge\] .* <- @py" | sed -E 's/^\[[0-9.:-]+\]\[ *[0-9]+\]//' | tail -n ${2:-400}

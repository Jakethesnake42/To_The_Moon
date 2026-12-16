#!/bin/bash
# Print the cargo/mission/driver log lines since a line number, plus the correction count.
L=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
tail -n +$1 $L | grep -a "Drive\]\|LogCargo\|LogMission\|world of\|  [BC][P-]\|Error for\|CONV\|CAPREAD\|Bridge\] [A-Z]" | grep -v "Phases:" | cut -c1-230
echo "CORRECTIONS: $(tail -n +$1 $L | grep -a -c 'Error for')"

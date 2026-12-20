#!/bin/bash
# Stage 14d check E (2P PIE, Lvl_PassengerRun, Mixed, run from Cruise, e.g. right after m14d_d2.sh): dock, everything to
# the DELIVERIES pad (CargoToZone All), sign, jump to the payout; the results on both machines must show
# "O-01 Oversize luggage: tuba case" at 400 and Mrs. Kowalski's note.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; mkdir -p $M14SHOTS
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
q() { $B "@py|import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe); $1" >/dev/null; sleep ${2:-0.6}; }
T=$(mark); $B "server|NavInput off"; sleep 0.5; $B "server|DockNow"; waitlog $T "Turnaround: the shore clock runs" 40 >/dev/null && echo TURNAROUND
$B "server|CargoToZone All"; sleep 3; S1=$(mark); $B "server|SignDelivery"; sleep 4
since $S1 "Kowalski\|O-01\|Receipt frozen" | head -6
P=$(mark); $B "server|MissionJump Payout"; waitlog $P "Run summary built" 30 >/dev/null; sleep 3
since $P "O-01\|Oversize\|Kowalski\|Run summary built" | head -8
stmt server >/dev/null; stmt client >/dev/null; sleep 1
q "m14probe.stmt_texts('server','S'); m14probe.stmt_texts('client','C')" 2
since $P "TXT" | grep -a "O-01\|Oversize\|tuba\|canoe\|clock\|Kowalski\|400" | cut -c1-220
q "d._lookers.clear()"; cap14 m14d_E_results${SFX:-}
echo "DONE $(mark)"

#!/bin/bash
# Stage 8 regression after stage 9: a stowaway caught and seated (s8_seatstow.sh, no offer) is never fined at the clamp.
# A fresh passenger run in AUTO Cruise, the stowaway revealed, tired and seated; AUTO flies on and docks (up to 300 s).
# Expect no "[Stowaway] Depot security found" line and no "Missed stowaway" fee.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
M=$(mark); echo "MARK $M"
bcruise >/dev/null
tail -n +$M $LOG | grep -aq "Run roll .*: 1 stowaway" || { $B "server|StowawaySpawn Rack"; sleep 1; }
$B "server|StowawayReveal"; sleep 2
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_seatstow.sh
waitlog $M "clamps close\|Docked at the depot" 300 >/dev/null; echo "DOCKED"; sleep 4
$B "server|TicketStatus"; sleep 1
tail -n +$M $LOG | grep -a "Depot security\|Missed stowaway\|stowaway.*fine\|clamps close\|TicketStatus:   S-0\|sat in 3" | grep -av "Bridge\]" | cut -c40-260

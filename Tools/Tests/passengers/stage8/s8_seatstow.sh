#!/bin/bash
# Stage 8: tire the loose stowaway (newest) and have the client lead it to row 3 (3A/3B free) and let go, so it sits
# (caught; it no longer bolts). Prints its TicketStatus line. Used between tests so two loose stowaways never mix logs.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
py "d._lookers.clear(); d.teleport('server', 170, -1300, 90)"
$B "server|StowawayTire" >/dev/null; sleep 0.8
for i in 1 2 3 4 5 6; do P2=$(mark); py "s8.place_tired(0, -1950)"; sleep 0.5; tail -n +$P2 $LOG | grep -aq "PLACE OK" && break; sleep 0.5; done
py "d.teleport('client', 0, -1865, 90)"; sleep 1
for g in 1 2 3; do sleep 1.2; py "s8.aim_stow('client', 10, True)"; sleep 0.8; G=$(mark); py "d._lookers.clear(); f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 1.2; tail -n +$G $LOG | grep -aq -- "-> Leading" && { echo "GRAB ok $g"; break; }; done
py "d.walk('client', 0, -2250, look='forward', speed=0.6)"; sleep 7
py "d.walk('client', 0, -2330, look='forward', speed=0.6)"; sleep 3
py "f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 2.5
M=$(mark); $B "server|TicketStatus" >/dev/null; sleep 1; tail -n +$M $LOG | grep -a "S-0[0-9] Mr. Nobody" | grep -av Bridge | cut -c40-200

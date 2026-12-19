#!/bin/bash
# Stage 8 test 2, part A (PIE 2P, Lvl_PassengerRun, after bcruise: a flying passenger run, seat belt sign on): the
# stowaway in the toilet (StowawaySpawn Toilet unless the run roll already hid one there). Shot s8_occupied: the
# OCCUPIED slider. The host Uses the cubicle door (real E): WC lines at 0.5 s (the rattle) and 1.5 s (burst open, the
# slider VACANT); shot s8_burst at 1.4 s. The client stands in the cabin's fore end looking aft (shot s8_bolt_aisle at
# 2.2 s: the stowaway bolting down the aisle). Tracks it on both machines for BOLT s (default 9).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
M=$(mark); echo "MARK $M"
tail -n +${RUNMARK:-$M} $LOG | grep -aq "hiding in the toilet" || { $B "server|StowawaySpawn Toilet"; sleep 1; }
$B "server|MissionHUD toggle" "client|MissionHUD toggle"
py "d._lookers.clear(); d.teleport('server', 20, -2330, 0); d.teleport('client', -70, -2200, 90)"; sleep 1.2
py "d.look_at('server', (110,-2328,150), True); d.look_at('client', (0,-1700,130), True)"; sleep 1.2
py "s8.cubicle('SHUT')"; sleep 0.3
cap8 s8_occupied
U=$(mark); py "f5.press('server','E',0.3,0.0); s8.track(${BOLT:-9}, 0.4, 'TOILET')"; echo "USE $U"
sleep 0.5; py "s8.cubicle('RATTLE')"
sleep 0.8; cap8 s8_burst
py "s8.cubicle('OPEN'); s8.state('OPEN')"
sleep 0.4; cap8 s8_bolt_aisle
sleep 1.2; cap8 s8_bolt_aisle2
sleep $(( ${BOLT:-9} - 3 ))
$B "server|TicketStatus"; sleep 1
tail -n +$M $LOG | grep -a "\[S8\] WC\|\[S8\] ST \|Stowaway\]\|Use begin\|Use complete\|refused\|rattle\|Rattle\|stuck" | grep -av "Bridge\]" | cut -c40-600

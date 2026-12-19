#!/bin/bash
# Stage 8 test 2, part B (after part A: the stowaway bolting about the hold): both crew go into the hold; the host seals
# the inner door from the room side (EVA_Wheel_Room, real E 2.4 s); s8.corner keeps the host 110 cm and the client 300 cm
# on either side of it until it gives up (Tired; shot s8_tired); the client takes its hand (real LMB; "Caught"), the
# host unseals the door, the client leads it to seat 3A (walks, lets go by it: it sits), then buckles it (real E 1.3 s).
# Shots s8_lead (mid-lead, both screens), s8_seated. LAGTAG names the shots for the lag run.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
T=${LAGTAG:-}
# sealed? (the wheel toggles, so each wheel step checks first)
sealed() { local m=$(mark); $B "server|EvaStatus" >/dev/null; sleep 0.6; tail -n +$m $LOG | grep -aq "inner door SEALED"; }
M=$(mark); echo "MARK $M"
# into the hold, then seal the inner door behind
py "d._lookers.clear(); d.teleport('client', 60, -1300, 90); d.teleport('server', 0, -1530, -90)"; sleep 1
sealed || { py "d.look_at('server', (0,-1590,140))"; sleep 0.3; py "f5.press('server','E',2.4,0.0)"; sleep 3.0; }
$B "server|EvaStatus"; sleep 0.5
# corner it
C=$(mark); py "s8.corner(24)"; sleep 1
for i in $(seq 1 60); do tail -n +$C $LOG | grep -aq "CORNER end" && break; sleep 0.4; done
py "d._lookers.clear(); s8.near_stow('client', 85); s8.aim_stow('server')"; sleep 0.6
py "s8.aim_stow('client', 10, True)"; sleep 0.8
cap8 s8_tired$T
py "s8.state('TIRED')"
# take its hand
py "d._lookers.clear(); f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 1.2
# the host unseals the door
# (from the cabin side: the hold-side wheel's Use trace hits InnerDoorBlocker while sealed, Docs/Gotchas.md)
sealed && { py "d._lookers.clear(); d.teleport('server', 0, -1730, 90)"; sleep 0.8; py "p.use('server','EVA_Wheel_Hold', 2.4)"; sleep 3.2; }
py "d._lookers.clear()"; $B "server|EvaStatus"; sleep 0.5
# lead it to 3A
py "s8.track(16, 0.5, 'LEAD$T')"
py "d.walk('client', 0, -1450, look='forward', speed=0.6)"; sleep 3
py "d.walk('client', 0, -1800, look='forward', speed=0.6)"; sleep 1.2
py "d.teleport('server', 65, -2270, 90); d.look_at('server', (0,-1750,120), True)"; sleep 0.8
cap8 s8_lead$T
sleep 1
py "d.walk('client', -30, -2330, look='forward', speed=0.6)"; sleep 6
py "f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 2
$B "server|TicketStatus"; sleep 0.5
# buckle it
py "d._lookers.clear(); d.teleport('client', -10, -2150, 180)"; sleep 0.8
py "s8.aim_stow('client', 0, True)"; sleep 0.6
py "f5.press('client','E',1.3,0.0)"; sleep 2.2
py "d._lookers.clear(); d.teleport('server', 30, -2330, 120); s8.aim_stow('server', 30, True)"; sleep 1
cap8 s8_seated$T
$B "server|TicketStatus"; sleep 1
py "d._lookers.clear()"
tail -n +$M $LOG | grep -a "\[S8\] CORNER\|\[S8\] ST \|Stowaway\]\|Nobody\|sealed\|unsealed\|Grab\]\|Caught\|caught\|belt\|Belt\|S-01" | grep -av "Bridge\]" | cut -c40-400

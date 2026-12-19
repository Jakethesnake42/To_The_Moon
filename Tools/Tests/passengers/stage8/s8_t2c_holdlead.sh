#!/bin/bash
# Stage 8 test 2, part C: lead a stowaway from the hold through the open inner door to seat 3B.
# SPAWN=0 reuses the newest stowaway (it must be bolting or about to bolt in the hold). A fresh rack stowaway (StowawaySpawn Rack: the newest one is the probes' S-01) is revealed by the client (real LMB on
# the case). Both crew stand at the two hold ends (s8.fixed) so it gives up. The client takes its hand (real LMB) and
# walks it (speed 0.6) via (0,-1450) and (0,-1800) to (30,-2330). Then the client lets go by 3B and buckles it
# (real E 1.3 s). Before the hand is taken the tired stowaway is moved (server) to (0,-1150) so the lead crosses the
# inner door whichever room it gave up in. The host stays out of the way at (150,-1700). Shot s8r_lead_door${LAGTAG} is taken mid-door.
# Pass: no "is stuck (led by" line, and the stowaway ends up buckled in 3B.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
T=${LAGTAG:-}
sealed() { local m=$(mark); $B "server|EvaStatus" >/dev/null; sleep 0.6; tail -n +$m $LOG | grep -aq "inner door SEALED"; }
M=$(mark); echo "MARK $M"
[ "${SPAWN:-1}" = 1 ] && { $B "server|StowawaySpawn Rack"; sleep 1.5; }
# open the inner door if sealed (cabin-side wheel)
sealed && { py "d._lookers.clear(); d.teleport('server', 0, -1730, 90)"; sleep 0.8; py "p.use('server','EVA_Wheel_Hold', 2.4)"; sleep 3.2; }
# reveal: the client grabs the case
py "d._lookers.clear(); d.teleport('client', 45, -1025, 40); d.teleport('server', 150, -700, -90)"; sleep 1
py "d.look_at('client', (133,-950,80), True)"; sleep 0.8
F=$(mark); py "s8.fixed(0, -1570, 0, -470, 3, 0.3, 'HOLDPIN$T', 20)"
[ "${SPAWN:-1}" = 1 ] && { py "f5.grab('client', None)"; sleep 0.5; }; py "d._lookers.clear()"
for i in $(seq 1 60); do tail -n +$F $LOG | grep -aq "HOLDPIN$T TIRED\|HOLDPIN$T timed" && break; sleep 0.4; done
sleep 0.5
# make sure it is tired in the middle of the hold (server move) so the lead has to cross the inner door
for i in $(seq 1 50); do P2=$(mark); py "s8.place_tired(0, -1150)"; sleep 0.5; tail -n +$P2 $LOG | grep -aq "PLACE OK" && break; sleep 0.5; done
# take its hand
py "s8.near_stow('client', 85); d.teleport('server', 150, -1700, 90)"; sleep 0.8
py "s8.aim_stow('client', 10, True)"; sleep 0.8
py "d._lookers.clear(); f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 1.2
# lead it through the inner door to 3B
py "s8.track(22, 0.5, 'HLEAD$T'); s8.leadwatch(14, 0.25, 'LW$T')"
py "d.walk('client', 0, -1450, look='forward', speed=0.6)"; sleep 3.5
py "d.walk('client', 0, -1800, look='forward', speed=0.6)"; sleep 1.6
py "d.look_at('server', (0,-1600,120), True)"; sleep 0.6
cap8 s8r_lead_door$T
sleep 2.5
py "d._lookers.clear(); d.walk('client', 30, -2330, look='forward', speed=0.6)"; sleep 7
py "f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 2
$B "server|TicketStatus"; sleep 0.5
# buckle it
py "d._lookers.clear(); d.teleport('client', 10, -2150, 0)"; sleep 0.8
py "s8.aim_stow('client', 0, True)"; sleep 0.6
py "f5.press('client','E',1.3,0.0)"; sleep 2.2
py "d._lookers.clear()"
$B "server|TicketStatus"; sleep 1
tail -n +$M $LOG | grep -a "PLACE OK\|LW$T \|HOLDPIN$T TIRED\|\[S8\] ST HLEAD\|Stowaway\]\|is stuck\|carry mode\|buckled\|S-0[12] \|walk to" | grep -av "Bridge\]" | sed 's/Location.*Actor:/Actor:/' | cut -c40-300

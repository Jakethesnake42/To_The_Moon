#!/bin/bash
# Stage 8 test 3 (PIE 2P, Lvl_PassengerRun, a flying passenger run with the stowaway hidden in the rack: the run roll or
# StowawaySpawn Rack): the crew out of the hold, EvaCycle open (the rules, no force) must be refused (the stowaway is an
# unsuited person in the hold); the HUD's bag line reads "1 unknown bag" (shot s8_unknownbag). Shot s8_rackcase: the
# suitcase with legs in the rack. Then the client unseals the inner door (cabin-side wheel, real E), walks into the hold
# and grabs the case (real LMB): the case tips open flat on the rack (OpenCase shown) and the stowaway bolts. Tracks the
# stowaway on both machines for 6 s (shot s8_bolt_hold 1.2 s after the grab).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionHUD toggle" "client|MissionHUD toggle"   # on (s8_ticks2 left it off)
py "d._lookers.clear(); d.teleport('server', 0, -1720, 90); d.teleport('client', 0, -1760, 90)"; sleep 1
$B "server|EvaCycle open"; sleep 2.5
$B "server|TicketStatus"; sleep 0.5
py "d.look_at('server', (60,-950,90), True); d.look_at('client', (60,-950,90), True)"; sleep 1.2
cap8 s8_unknownbag${LAGTAG:-}
# the inner door: unseal from the cabin side (the cycle sealed it)
py "d.look_at('client',(0,-1643,140))"; sleep 0.3
py "f5.press('client','E',2.4,0.0)"; sleep 3.2
$B "server|EvaStatus"; sleep 0.5
# the suitcase with legs, from the aisle by the rack
$B "server|MissionHUD toggle" "client|MissionHUD toggle"
py "d._lookers.clear(); d.teleport('server', -40, -1080, 60); d.teleport('client', -20, -880, -60)"; sleep 1.2
py "d.look_at('server', (133,-950,80), True); d.look_at('client', (133,-950,80), True)"; sleep 1.2
cap8 s8_rackcase${LAGTAG:-}
py "s8.state('PRE'); s8.rack('PRE')"; sleep 0.5
# the client grabs the case
py "d._lookers.clear(); d.teleport('client', 30, -950, 0)"; sleep 1
py "d.look_at('client', (133,-950,85), True)"; sleep 0.8
G=$(mark); py "f5.grab('client', None); s8.track(6, 0.4, 'RACK')"; sleep 0.6
py "s8.rack('OPEN'); s8.state('OPEN')"; sleep 0.6
py "d._lookers.clear(); d.look_at('server', (60,-1100,100), True)"; sleep 0.1
cap8 s8_bolt_hold${LAGTAG:-}
sleep 1.5
cap8 s8_opencase${LAGTAG:-}
sleep 3
$B "server|TicketStatus"; sleep 1
$B "server|MissionHUD toggle" "client|MissionHUD toggle"
tail -n +$M $LOG | grep -a "\[S8\]\|Stowaway\|EvaCycle\|refused\|Ticket\|unknown bag\|Grab\]\|Wheel\|seal" | grep -av "Bridge\]" | cut -c40-600

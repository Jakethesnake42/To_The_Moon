#!/bin/bash
# Dome terminal T1, the cargo check (Lvl_CargoRun, 2P PIE running, lag set): LaunchNow, AUTO docking (DockAuto clean)
# still latches; then both crew walk from the deck through GATE 1 and the tube into the dome and round the pylon (real
# walking, not teleports), one walks into the dome wall (it must hold him); NavMesh paths; CargoToZone + SignDelivery
# still pay. Shots: the walk.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t1_lib.sh
loadt1
M=$(mark); echo "MARK $M"
$B "server|NavField off"; sleep 0.3; $B "server|MissionStart Cargo"; sleep 2
t "d._lookers.clear(); d.teleport('server', 60, -1380, -90); d.teleport('client', -60, -1300, -90)" 1
$B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
L=$(mark); $B "server|LaunchNow"
waitlog $L "Arrival distance reached" 200 >/dev/null; echo "ARRIVE $(mark)"; $B "server|DockAuto clean"
waitlog $L "Docking: LATCHED" 120 >/dev/null; echo "LATCHED $(mark)"
waitlog $L "Phase 7/9" 30 >/dev/null; sleep 2
t "t.vis('client', 'docked'); t.navpaths('cargo docked')" 1
t "d.teleport('server', 60, -1000, 90); d.teleport('client', -60, -1000, 90)" 1
t "d.teleport('server', 60, 300, 90); d.teleport('client', -60, 250, 90)" 1.5
W=$(mark)
wk server 0 1000 20; wk client 0 900 20
capd t1_cargo_walk_tube
wk server 400 2600 25; wk client -400 2700 25
wk server 300 3600 20; wk client -300 3700 20
t "d.look_at('server', (0, 600, 200), keep=True); d.look_at('client', (0, 3200, 300), keep=True)" 1.5
capd t1_cargo_walk_dome
t "d._lookers.clear()" 0.3
wk server 1600 3200 12
t "e=d.server_pawn('server').get_actor_location(); t.log('EDGE server at (%.0f, %.0f, %.0f) after walking at the wall' % (e.x, e.y, e.z))" 0.5
wk server 0 600 30; wk client 0 600 30
$B "server|CargoToZone All"; sleep 2.5; $B "server|SignDelivery"; sleep 6
echo "== log"; tlog $M | grep -av "PD " | head -60
since $W "walk \(ARRIVED\|TIMEOUT\)" | cut -c60-250
since $M "NET\|LogPayout" | cut -c30-250 | tail -4
echo "DONE $(mark)"

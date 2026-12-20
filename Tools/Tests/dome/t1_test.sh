#!/bin/bash
# Dome terminal T1 test (Docs/DomeTerminal_Plan.md "Test plan", as far as the gray box goes). Lvl_PassengerRun, 2P PIE
# (listen server + 1 client) already running, lag set (net_lag.sh 100 2). One passenger run, AUTO all the way:
#  - host in the pilot seat: the approach at 2 km and at the gate hoop (the dome and spire from the cockpit);
#  - client at the docking station: the DOCK feed at 35 m and 3 m (the target against the backboard), the latch;
#  - Shore Leave: the door opens, passengers unbelted; three are sent to the dome (AI MoveTo on the server) and tracked
#    on both machines through GATE 1 into the dome; NavMesh paths on the server's dynamic nav;
#  - shots: the gangway from the rear door, the dome from GATE 1, the pylon; frame times at GATE 1 (2 windows).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t1_lib.sh
loadt1
M=$(mark); echo "MARK $M"
$B "server|NavField off"; sleep 0.3
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
t "d._lookers.clear(); d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
t "d.teleport('server', -58, -2620, -90)" 0.8
t "p.use('server', 'FD_PilotSeat')" 2.5
t "d.teleport('client', 152, -1830, 90)" 0.6
t "d.look_at('client', (152, -1644, 190), keep=True)" 0.5
$B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
L=$(mark); $B "server|LaunchNow"
waitlog $L "Cruise" 90 >/dev/null; echo "CRUISE $(mark)"
# Workaround (20 Dec 2026): a passenger run launched with LaunchNow runs dry about 50 s into Cruise (AUTO burns at the
# fallback leg rate through the 60 s Boarding-pass Check), then crawls the approach and the 600 s timeout force-latches.
# FUEL=0 leaves it alone to show that.
[ "${FUEL:-1}" = "1" ] && { $B "server|NavFuel 100"; sleep 0.5; }
t "f7.gate_at(2000, 400)"
waitlog $L "GATEAT 2000" 400 >/dev/null; t "t.look_dome('server')" 1.0; capd t1_approach_2km; t "t.frames(4, 'approach 2 km')"
waitlog $L "Arrival distance reached" 300 >/dev/null; echo "ARRIVE $(mark)"; $B "server|DockAuto clean"
[ "${FUEL:-1}" = "1" ] && $B "server|NavFuel 100"
waitlog $L "Phase Approach -> Turnaround" 90 >/dev/null; t "t.look_dome('server')" 0.6; capd t1_approach_gatehoop; t "t.frames(4, 'gate hoop')"
waitlog $L "Phase Turnaround -> BackIn" 60 >/dev/null; sleep 0.6
t "f7.feed('client', 't1_r35')"; capd t1_dock_r35
t "f7.range_at(3.0, 'client')"
waitlog $L "RANGEAT 3" 90 >/dev/null; t "f7.feed('client', 't1_r03')"; capd t1_dock_r03
waitlog $L "Docking: LATCHED" 60 >/dev/null; echo "LATCHED $(mark)"
S=$(waitlog $L "Shore Leave" 60 >/dev/null; mark); echo "SHORE $S"; sleep 2
t "d.key('server', 'SpaceBar', 0.2)" 1.5
t "t.vis('server', 'docked'); t.vis('client', 'docked'); t.bodies('docked')" 1
t "t.navpaths('docked')" 1
t "d.teleport('server', -150, -520, 90)" 1; t "p.use('server', 'PF_DoorLatch', 1.8)" 2.8; t "p.use('server', 'PF_DoorButton_Inside', 0.2)" 4
$B "server|PaxUnbelt All"; sleep 1.5; $B "server|PaxStand All"; sleep 12
t "s13.paxpos('server', 'out')"
D=$(mark)
t "t.send('P-01', 300, 3000); t.send('P-02', -400, 3300); t.send('P-03', 0, 2300)" 0.5
t "t.paxdome(['P-01', 'P-02', 'P-03'], 50, 1.0, 'walk')"
t "d.teleport('server', 0, 300, 90)" 0.8; t "d.look_at('server', (0, 3200, 250), keep=True)"
t "d.teleport('client', 0, -1000, 90)" 0.6; t "d.teleport('client', 0, -470, 90)" 0.8; t "d.look_at('client', (0, 700, 230), keep=True)"
sleep 6; capd t1_walk_gate1_and_door
t "d.teleport('server', 0, 520, 90)" 1.0
sleep 14; capd t1_walk_dome_from_gate1
waitlog $D "PAXDOME walk done" 45 >/dev/null
# the art shots: the gangway from the rear door (client), the dome from GATE 1 (server); debug HUD lines off
$B "server|MissionHUD" "client|MissionHUD" "server|NextStep off" "client|NextStep off"; sleep 1
t "d.look_at('client', (0, 700, 230), keep=True); d.look_at('server', (0, 3200, 300), keep=True)" 1.5
capd t1_gangway_door__dome_gate1
$B "server|stat unit"; t "t.frames(5, 'GATE 1, 2 windows')" 6; capd t1_gate1_statunit; $B "server|stat none"; sleep 0.5
$B "server|stat gpu"; sleep 4; capd t1_gate1_statgpu; $B "server|stat none"; sleep 0.5
# the pylon, both machines
t "d.teleport('server', 0, 1900, 90)" 0.8; t "d.teleport('server', -600, 2500, 45)" 0.8; t "d.look_at('server', (0, 3200, 300), keep=True)"
t "d.teleport('client', 0, 1900, 90)" 0.8; t "d.teleport('client', 500, 2450, 135)" 0.8; t "d.look_at('client', (0, 3200, 300), keep=True)"
sleep 2; capd t1_pylon
t "t.frames(5, 'in the dome, 2 windows')" 6
$B "server|stat gpu"; sleep 4; capd t1_pylon_statgpu; $B "server|stat none"; sleep 0.5
$B "server|stat unit"; sleep 4; capd t1_pylon_statunit; $B "server|stat none"; sleep 0.5
# looking back from the dome's far side: the dome, the tube, GATE 1 and the ship
t "d.teleport('server', 0, 4300, -90)" 0.8; t "d.look_at('server', (0, 600, 300), keep=True)"
t "d.teleport('client', 1100, 3900, -135)" 0.8; t "d.look_at('client', (9000, 14200, -2300), keep=True)"
sleep 2; capd t1_dome_back_and_earth
t "s13.paxpos('server', 'end'); s13.paxpos('client', 'end')" 1
t "t.navpaths('end')" 1
echo "== log"; tlog $M | grep -av "PD walk" | head -120
echo "== walk"; tail -n +$D $LOG | grep -a "PD walk" | cut -c60-400 | awk 'NR%5==1' | head -14
echo "DONE $(mark)"

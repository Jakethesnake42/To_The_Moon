#!/bin/bash
# Dome terminal T2 + T3 Review 7 re-test (a929020, 17de4a0, X1) (Docs/DomeTerminal_Plan.md "Test plan"). Lvl_PassengerRun with t2_place.py, 2P PIE (listen
# server + 1 client) running, lag set (net_lag.sh 100 2). One passenger run, AUTO all the way, no fuel workaround
# (FUEL=1 puts NavFuel 100 back):
#  - fuel at Cruise, at Arrival and at the latch (NavFuel with no argument prints the tank);
#  - host in the pilot seat: the dome at the gate hoop (art shot); client at the docking station: the DOCK feed at 35 m
#    and 3 m (the target against the kit backboard), the latch;
#  - the flip board on both machines from the back-in through shore leave (BW lines: every change, so a flip shows as
#    a run of mid-flip texts);
#  - Shore Leave: the door opens, passengers unbelted, free time (ShoreFree): where they go on their own (dome points),
#    then P-01..P-03 sent to a chair, the board and PANE 14 if they did not go;
#  - art shots with the debug HUD off: the gangway from the rear door, the dome from GATE 1, the pylon close up,
#    PANE 14, the customs shutter; frame times in the dome.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t2_lib.sh
loadt2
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
$B "server|NavFuel"; sleep 0.3
L=$(mark); $B "server|LaunchNow"
waitlog $L "Cruise" 90 >/dev/null; echo "CRUISE $(mark)"; $B "server|NavFuel"
[ "${FUEL:-0}" = "1" ] && { $B "server|NavFuel 100"; sleep 0.5; }
waitlog $L "Arrival distance reached" 400 >/dev/null; echo "ARRIVE $(mark)"; $B "server|NavFuel"; sleep 0.3; $B "server|DockAuto clean"
waitlog $L "Phase Approach -> Turnaround" 120 >/dev/null; t "t2.look_dome('server')" 0.6; capt t2r7_approach_gatehoop; t "t.frames(4, 'gate hoop')"
waitlog $L "Phase Turnaround -> BackIn" 60 >/dev/null; sleep 0.6
t "t2.boardwatch(150, 'run', maxlog=40)" 0.2
t "f7.feed('client', 't2r7_r35')"; capt t2r7_dock_r35
t "f7.range_at(3.0, 'client')"
waitlog $L "RANGEAT 3" 90 >/dev/null; t "f7.feed('client', 't2r7_r03')"; capt t2r7_dock_r03
waitlog $L "Docking: LATCHED" 90 >/dev/null; echo "LATCHED $(mark)"; $B "server|NavFuel"
S=$(waitlog $L "Shore Leave" 60 >/dev/null; mark); echo "SHORE $S"; sleep 2
t "d.key('server', 'SpaceBar', 0.2)" 1.5
t "t2.vis('server', 'docked'); t2.vis('client', 'docked'); t.bodies('docked'); t2.board('server', 'docked'); t2.board('client', 'docked')" 1
t "t.navpaths('docked')" 1
t "d.teleport('server', -150, -520, 90)" 1; t "p.use('server', 'PF_DoorLatch', 1.8)" 2.8; t "p.use('server', 'PF_DoorButton_Inside', 0.2)" 4
$B "server|PaxUnbelt All"; sleep 1.5; $B "server|PaxStand All"; sleep 3
$B "server|ShoreFree"; sleep 1
D=$(mark)
t "t.paxdome(['P-01', 'P-02', 'P-03', 'P-04'], 70, 2.0, 'free')"
# crew: client at the rear door looking down the gangway, server at GATE 1 looking at the dome
t "d.teleport('server', 0, 300, 90)" 0.8; t "d.teleport('server', 0, 520, 90); d.look_at('server', (0, 3200, 300), keep=True)" 0.8
t "d.teleport('client', 0, -1000, 90)" 0.6; t "d.teleport('client', 0, -470, 90)" 0.8; t "d.look_at('client', (0, 700, 230), keep=True)"
for k in $(seq 1 12); do sleep 5; t "t2.at_points('free $k')" 0.3; done
capt t2r7_free_gate1_and_door
t "s13.paxpos('server', 'free'); s13.paxpos('client', 'free')" 1
$B "server|ShoreStatus"; sleep 1
# anyone not at a dome point: send P-01 to a chair, P-02 to the board, P-03 to PANE 14 (reachability on the NavMesh)
for k in 1 2 3 4 5 6 7 8; do sleep 5; t "t2.at_points('late $k')" 0.3; done
# the art shots: HUD lines off
$B "server|MissionHUD" "client|MissionHUD" "server|NextStep off" "client|NextStep off"; sleep 1
t "d.look_at('client', (0, 700, 230), keep=True); d.look_at('server', (0, 3200, 300), keep=True)" 1.5
capt t2r7_gangway_door__dome_gate1
# the pylon close up (both), then PANE 14 (server) and the customs shutter (client)
t "d.teleport('server', 0, 1900, 90)" 0.8; t "d.teleport('server', -250, 2800, 60)" 0.8; t "d.look_at('server', (0, 3200, 290), keep=True)"
t "d.teleport('client', 0, 1900, 90)" 0.8; t "d.teleport('client', 300, 2850, 135)" 0.8; t "d.look_at('client', (0, 3200, 300), keep=True)"
sleep 2; capt t2r7_pylon
t "t.frames(5, 'at the pylon, 2 windows')" 6
$B "server|stat gpu"; sleep 4; capt t2r7_pylon_statgpu; $B "server|stat none"; sleep 0.5
$B "server|stat unit"; sleep 4; capt t2r7_pylon_statunit; $B "server|stat none"; sleep 0.5
t "d.teleport('server', -300, 3600, 126); d.look_at('server', (-1000, 4200, 650), keep=True)" 0.8
t "d.teleport('client', 500, 3500, 0)" 0.8; t "d.look_at('client', (1401, 2745, 220), keep=True)" 0.8
sleep 2; capt t2r7_pane14__customs
# looking back from the far side: the dome, the tube, GATE 1, the ship; the client toward the Earth through the glass
t "d.teleport('server', 0, 4300, -90)" 0.8; t "d.look_at('server', (0, 600, 300), keep=True)"
t "d.teleport('client', 1100, 3900, -135)" 0.8; t "d.look_at('client', (9000, 14200, -2300), keep=True)"
sleep 2; capt t2r7_dome_back_and_earth
t "s13.paxpos('server', 'end'); s13.paxpos('client', 'end'); t2.board('server', 'end'); t2.board('client', 'end')" 1
# the chime (a929020): the client in the dome hears the dome speaker's chime only, the host aboard the ship PA's 2D chime
t "d.teleport('client', 0, 1900, 90)" 0.6; t "d.teleport('client', 300, 2600, 90); d.look_at('client', (0, 3200, 280), keep=True)" 0.6
t "d.teleport('server', 0, -300, 90)" 0.6; t "d.teleport('server', 0, -1300, -90)" 1
$B "client|au.Debug.Sounds 1" "server|au.Debug.Sounds 1"; sleep 1.5
C=$(mark); $B "server|PaxAboard All"; sleep 1.2; capt t2r7_chime_dome_client__aboard_server; sleep 1.5; capt t2r7_chime_b
$B "client|au.Debug.Sounds 0" "server|au.Debug.Sounds 0"
tail -n +$C $LOG | grep -a "\[PA\]\|all aboard\|DomeHorn\|Chime\|chime" | cut -c12-24,30-250 | head
echo "== log"; ttlog $M | grep -av "PD \(free\|sent\)" | head -150
echo "== board"; tail -n +$M $LOG | grep -a "T2T\] BWSET" | cut -c40-250 | head -60
echo "== walk"; tail -n +$D $LOG | grep -a "PD \(free\|sent\)" | cut -c60-400 | awk 'NR%4==1' | head -16
echo "DONE $(mark)"

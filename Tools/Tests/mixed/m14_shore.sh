#!/bin/bash
# Stage 14a: a mixed run's shore leave for real, without the flight (DockNow): board, strap, launch, dock at once,
# unload the three crates, sign, seat belt sign off, wait for the passengers to go ashore, horn, wait for them to walk
# back by themselves. The players stay aboard (no crew shuttle fee). Shots m14_shore_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
M=$(mark); echo "MARK $M"
q() { $B "@py|import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe); $1" >/dev/null; sleep ${2:-0.6}; }
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.5
$B "server|MissionStart Mixed"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
q "m14probe.place('C-01', -80, -725, 40)"; q "m14probe.place('C-03', -80, -1035, 40)"; q "m14probe.place('C-04', -80, -1335, 40)"
q "m14probe.place('L-01', 102, -840, 45)"; q "m14probe.place('L-02', 102, -900, 45)"; q "m14probe.place('L-03', 102, -960, 45)"; q "m14probe.place('L-04', 102, -880, 120)" 2
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Phase 5/11: Cruise" 150 >/dev/null; echo "CRUISE"
$B "server|DockNow"; waitlog $M "Phase 8/11: Cargo Unload" 30 >/dev/null; echo "UNLOAD"
# the host opens the rear door for real (latch, then the inside button), as players do to unload
$B "@py|import pf_driver as p; p.go('server','PF_DoorLatch')"; sleep 0.8; $B "@py|import pf_driver as p; p.use('server','PF_DoorLatch',1.8)"; sleep 2.6
$B "@py|import pf_driver as p; p.go('server','PF_DoorButton_Inside')"; sleep 0.8; $B "@py|import pf_driver as p; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 4
sleep 2; $B "server|CargoToZone C-01"; sleep 1; $B "server|CargoToZone C-03"; sleep 1; $B "server|CargoToZone C-04"; sleep 2
$B "server|SignDelivery"; waitlog $M "Phase 9/11: Shore Leave" 20 >/dev/null; echo "SHORE"
$B "server|SeatBeltSign off"; sleep 1; $B "server|PaxUnbelt All"; sleep 1   # passengers only head ashore once unbelted (players unbuckle them)
waitlog $M "Shore leave: free time starts" 90 >/dev/null; echo "FREE TIME"; sleep 25
$B "server|ShoreStatus"; sleep 1
q "d.teleport('server', 0, -560, 90); d.set_view('server', -5, 90)" 1.5; cap14 m14_shore_ashore
$B "server|ShoreHorn"; waitlog $M "Shore leave: all aboard" 120 >/dev/null && echo "ALL BACK" || echo "NOT ALL BACK"
$B "server|ShoreStatus"; sleep 1
echo "DONE $(mark)"

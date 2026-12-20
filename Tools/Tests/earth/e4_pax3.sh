#!/bin/bash
# Earth launch E4 run 2c (2P PIE on Lvl_PassengerRun already running, lag set): a Mixed run all on AUTO, passengers
# SEATED and unbelted, the gyro ON, crates strapped. Check: nobody thrown from a seat (or stumbling) on the roll or in
# the climb. Stops at the top of the climb.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE4; source mixed/m14_lib.sh >/dev/null 2>&1
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth'; sys.path.insert(0,p) if p not in sys.path else None" >/dev/null
Q="import importlib, e4t, e1t, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1t, e3t, e4t; importlib.reload(e4t)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|EventBlowoutRoll off" "server|NavField template"; sleep 0.5
$B "server|MissionStart Mixed"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-2100,-90); d.teleport('client',-60,-2000,-90)" 1
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|PaxUnbelt All"; sleep 1
$B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -58, -2620, -90)" 0.8
q "p.use('client', 'FD_PilotSeat')" 2
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 60, -2050, 90); d.set_view('server', -12, 90)" 0.8
R=$(waitlog $K "Takeoff: throttle up" 150 >/dev/null; mark); echo "ROLL $R"
$B "server|PaxStatus"; sleep 4
cap14 e4_D_roll_seated
waitlog $R "LIFT-OFF" 40 >/dev/null; sleep 4
cap14 e4_D_climb_seated
waitlog $R "Takeoff done" 40 >/dev/null; sleep 0.5
$B "server|PaxStatus"; sleep 1
echo "== log"; tail -n +$K $LOG | grep -a "\[Nav\] Takeoff\|Roll consequences\|\[Pax\] .* \(thrown\|stumbles\)\|SEAT BELTS\|Fee recorded\|PaxStatus\|mood" | grep -av "Bridge\]\|unbelted under the lit\|call button" | cut -c12-24,30-260 | head -60
echo "DONE $(mark)"

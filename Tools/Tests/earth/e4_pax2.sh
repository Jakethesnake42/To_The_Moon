#!/bin/bash
# Earth launch E4 run 2b (2P PIE on Lvl_PassengerRun already running, lag set): a Mixed run, passengers SEATED and
# unbelted, the gyro ON, crates loose in the hold (CARGO STRAPS undone), the cargo door unlatched and OPEN at off-block.
# The client pilots: AUTO taxis to 250 m along, the client takes it at about 6.5 m/s and AUTO comes back on 10 m before
# the bar (E3 recheck: a firm stop just short, loose cargo jolts once). Then AUTO lines up, rolls and climbs. Checks: the
# door fee at the roll, "Lost on the runway" / "Lost in the climb" as loose things slide out of the open door, nobody
# thrown from a seat on the roll or in the climb (gyro on), the EVA airlock CYCLE refused on the roll and in the climb
# (EvaCycle open), the cargo door button in the climb.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE4; source mixed/m14_lib.sh >/dev/null 2>&1
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth'; sys.path.insert(0,p) if p not in sys.path else None" >/dev/null
Q="import importlib, e4t, e4look, e1t, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1t, e3t, e4t, e4look; importlib.reload(e4t); importlib.reload(e4look)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|EventBlowoutRoll off" "server|NavField template"; sleep 0.5
$B "server|MissionStart Mixed"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-2100,-90); d.teleport('client',-60,-2000,-90)" 1
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PaxUnbelt All"; sleep 1
for i in Door Cart Gyro Hose; do $B "server|CheckSign $i"; sleep 0.5; done
# the door: unlatch, then open
q "d.stop('server'); p.go('server','PF_DoorLatch')" 1.2
q "p.use('server','PF_DoorLatch',1.9)" 2.8
q "d.stop('server'); p.go('server','PF_DoorButton_Inside')" 1.2
q "p.use('server','PF_DoorButton_Inside',0.2)" 5
$B "server|ChecklistStatus"; sleep 0.8; $B "server|PaxStatus"; sleep 0.8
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
q "d.teleport('server', 60, -2050, -90); d.set_view('server', -12, 90)" 0.8
q "d.set_view('client', 0, -90)" 0.3
q "e4t.run(600, 'bar', auto_at=10.0, take_at=250.0, bar_speed=6.5)" 0.5
A=$(waitlog $K "E4T\] STATE barauto" 150 >/dev/null; mark)
waitlog $A "Gibby Ground: holding short\|AUTO overran\|incursion" 20 >/dev/null; sleep 0.8
cap14 e4_C3_auto10b
$B "server|ttm.Taxi status" "server|PaxStatus"; sleep 0.5
R=$(waitlog $A "Takeoff: throttle up" 90 >/dev/null; mark); echo "ROLL $R"
sleep 2; $B "server|EvaCycle open"; sleep 1.5
cap14 e4_D_roll_door2
waitlog $R "LIFT-OFF" 40 >/dev/null; sleep 2.5
$B "server|EvaCycle open"; sleep 0.5
q "d.stop('server'); p.go('server','PF_DoorButton_Inside')" 1.0
q "p.use('server','PF_DoorButton_Inside',0.2)" 1.5
cap14 e4_D_climb_door2
waitlog $R "Takeoff done" 40 >/dev/null; sleep 3; q "e4t.stop()" 0.5
waitlog $K "Phase.*Cruise" 90 >/dev/null; sleep 3
$B "server|MissionStatus"; sleep 1; $B "server|PaxStatus"; sleep 1
echo "== log"; tail -n +$M $LOG | grep -a "\[Nav\] Takeoff\|\[Nav\] Taxi\|Gibby Ground\|\[PA\]\|Roll consequences\|\[Pax\] .* \(thrown\|stumbles\)\|Rough\|Lost \|Late rotate\|Cart clamp\|CARGO DOOR\|airlock\|Airlock\|EVA\]\|cycl\|refus\|Fee recorded\|E4T\] \(STATE\|GEAR\|SUM\|STEP\|MARK\|RUN\|END\|ERR\|SEND\)\|PaxStatus\|Use begin\|SEAT BELTS\|mood\|Checklist\|  [A-Z]* *:" | grep -av "Bridge\]\|LogPython: \[PX\]" | cut -c12-24,30-300 | head -170
echo "== rows"; tail -n +$K $LOG | grep -a "E4T\] ROW" | cut -c40-330 | head -200
echo "DONE $(mark)"

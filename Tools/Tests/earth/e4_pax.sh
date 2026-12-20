#!/bin/bash
# Earth launch E4 run 2 (2P PIE on Lvl_PassengerRun already running, lag set): a Mixed run with the client flying by
# hand (e4t 'grass' then 'late'). Passengers aboard and STANDING, crates loose in the hold (CARGO STRAPS undone), the
# cart unclamped and the cargo door left open (both armed at off-block), the gyro on.
#   E3 recheck: ~55 s on the right-hand grass at about 3 m/s over the edge posts (moods before / after, no stumbles from
#   the bumps; the post's log number = its fee number), back to the line, a full-brake hard stop (stumbles at most once
#   per 3 s each), then fast at the bar and AUTO back on 10 m before it (a firm stop just short; cargo jolts once).
#   At the hold short everyone sits down (unbelted). E4: at the line-up the client takes the roll at full throttle and
#   never pulls back (late rotate: one jolt, the unbelted thrown, "Rough rotation"); the door fee at the roll, the cart's
#   kick 2 s in, losses "on the runway" / "in the climb"; the host tries the EVA airlock CYCLE on the roll and in the
#   climb and the cargo door button in the climb.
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
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PaxUnbelt All"; sleep 0.6; $B "server|PaxStand All"; sleep 1
for i in Door Cart Gyro Hose; do $B "server|CheckSign $i"; sleep 0.5; done
# arm the cart (unclamp) and the door (open)
q "d.stop('server'); p.go('server','PF_CartBay')" 1.2
q "p.use('server','PF_CartBay',1.4)" 2.5
q "d.stop('server'); p.go('server','PF_DoorButton_Inside')" 1.2
q "p.use('server','PF_DoorButton_Inside',0.2)" 4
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
q "e4t.run(600, 'grass', auto_at=10.0, then_late=True, grass_end=230.0)" 0.5
G=$(waitlog $K "E4T\] MARK on the grass" 90 >/dev/null; mark); $B "server|PaxStatus"; echo "GRASS $G"
sleep 20; cap14 e4_C2_grass
B2=$(waitlog $G "E4T\] STATE back" 90 >/dev/null; mark); $B "server|PaxStatus"; echo "BACK $B2"
waitlog $B2 "E4T\] STATE brake" 40 >/dev/null; sleep 1.0
cap14 e4_C2_hardstop
sleep 4; $B "server|PaxStatus"
A=$(waitlog $B2 "E4T\] STATE barauto" 90 >/dev/null; mark)
waitlog $A "Gibby Ground: holding short\|AUTO overrun\|let that one slide\|incursion" 20 >/dev/null; sleep 0.8
cap14 e4_C3_auto10
$B "server|ttm.Taxi status"; sleep 0.3
$B "server|PaxSeat All"; sleep 1.5
R=$(waitlog $A "Takeoff: throttle up" 90 >/dev/null; mark); echo "ROLL $R"
q "d.stop('server'); p.go('server','EVA_CyclePanel_Hold')" 1.0
q "p.use('server','EVA_CyclePanel_Hold',0.3)" 1.5
cap14 e4_D_roll_door
waitlog $R "LATE ROTATE\|LIFT-OFF" 60 >/dev/null; sleep 0.3
cap14 e4_D_laterotate
waitlog $R "LIFT-OFF" 30 >/dev/null; sleep 2
q "p.use('server','EVA_CyclePanel_Hold',0.3)" 1.5
q "d.stop('server'); p.go('server','PF_DoorButton_Inside')" 1.0
q "p.use('server','PF_DoorButton_Inside',0.2)" 1.5
cap14 e4_D_climb_door
waitlog $R "Takeoff done" 40 >/dev/null; sleep 3; q "e4t.stop()" 0.5
waitlog $K "Phase.*Cruise" 30 >/dev/null; sleep 3
$B "server|MissionStatus"; sleep 1; $B "server|PaxStatus"; sleep 1
echo "== log"; tail -n +$M $LOG | grep -a "\[Nav\] Takeoff\|\[Nav\] Taxi\|Gibby Ground\|\[PA\]\|Roll consequences\|\[Pax\]\|Rough\|Lost \|Late rotate\|Cart\|cart\|door\|Door\|airlock\|Airlock\|EVA\]\|cycl\|refus\|Refus\|edge post\|Fee recorded\|E4T\] \(STATE\|GEAR\|SUM\|STEP\|MARK\|RUN\|END\|ERR\|SEND\)\|PaxStatus\|  P-0\|mood\|Mood\|Checklist\|  [A-Z]* *:" | grep -av "Bridge\]\|LogPython: \[PX\]" | cut -c12-24,30-330 | head -150
echo "== rows"; tail -n +$K $LOG | grep -a "E4T\] ROW" | cut -c40-330 | head -200
echo "== fees"; tail -n +$K $LOG | grep -a "NET\|Fee\|fee" | grep -av "Bridge" | cut -c30-260 | head -30
echo "DONE $(mark)"

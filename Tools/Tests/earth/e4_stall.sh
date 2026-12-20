#!/bin/bash
# Earth launch E4 run 3 (2P PIE on Lvl_CargoRun already running, lag set): a cargo run with the GYRO OFF (armed at
# off-block; the "Rough ride" fee at the roll, a stronger shake). The client flies by hand (e4t 'bar' then 'stall'):
# AUTO taxis to 250 m along, the client takes it at about 6.5 m/s, full throttle from 9 m out, AUTO back on 3 m before
# the bar (it cannot stop: "let that one slide", no incursion fee, stops within about 3 m past it, waits, lines up).
# At the line-up: AUTO off, full throttle, S held from 74 m/s until the STALL (HUD line, the horn in the cockpit only,
# the shudder), then let go: the nose drops by itself. The host stands in the hold.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE4; source mixed/m14_lib.sh >/dev/null 2>&1
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth'; sys.path.insert(0,p) if p not in sys.path else None" >/dev/null
Q="import importlib, e4t, e4look, e1t, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1t, e3t, e4t, e4look; importlib.reload(e4t); importlib.reload(e4look)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
# The driver's key-up tick can be gone after a PIE restart (keys then stay held): release, clear, re-register
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -40, -2720, -90)" 0.8
q "p.aim('server','PF_GyroToggle')" 1.0
q "p.use('server','PF_GyroToggle')" 1.5
$B "server|ChecklistStatus"; sleep 0.8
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
q "d.teleport('server', 60, -1380, -90); d.set_view('server', -5, -90)" 0.8
q "d.set_view('client', 0, -90)" 0.3
q "e4t.run(600, 'bar', auto_at=3.0, then_stall=${STALL:-True}, bar_speed=${BARV:-6.5})" 0.5
A=$(waitlog $K "E4T\] STATE barauto" 150 >/dev/null; mark)
waitlog $A "let that one slide\|AUTO overrun\|incursion" 15 >/dev/null; sleep 2.5
cap14 e4_C3_auto3${SFX}
$B "server|ttm.Taxi status"; sleep 0.3
R=$(waitlog $A "Takeoff: throttle up" 90 >/dev/null; mark); echo "ROLL $R"
sleep 3; cap14 e4_D_roll_gyrooff${SFX}
if [ "${STALL:-True}" = "True" ]; then S=$(waitlog $R "STALL at" 60 >/dev/null; mark); q "e4t.stalled()" 0.1; sleep 0.6; cap14 e4_D_stall${SFX}; fi
waitlog $R "Takeoff done" 60 >/dev/null; sleep 3; q "e4t.stop()" 0.5
$B "server|MissionStatus"; sleep 1
echo "== log"; tail -n +$M $LOG | grep -a "\[Nav\] Takeoff\|\[Nav\] Taxi\|Gibby Ground\|\[PA\]\|Roll consequences\|Rough\|Lost \|STALL\|stall\|Fee recorded\|roughness\|E4T\] \(STATE\|GEAR\|SUM\|STEP\|MARK\|RUN\|END\|ERR\|SEND\)\|Checklist\|  [A-Z]* *:" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -120
echo "== rows"; tail -n +$K $LOG | grep -a "E4T\] ROW" | cut -c40-330 | head -200
echo "== fees"; tail -n +$K $LOG | grep -a "NET\|Fee\|fee" | grep -av "Bridge" | cut -c30-260 | head -30
echo "DONE $(mark)"

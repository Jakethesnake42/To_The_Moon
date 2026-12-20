#!/bin/bash
# Earth launch E4 run 1 (2P PIE on Lvl_CargoRun already running, lag set): a clean cargo run on the launch key, all on
# AUTO (the client seated as pilot, the host in the hold by the docking station). Before the launch: the gate sky (puffs
# per view at 8 headings, 2 shots) and the gear from outside (down). The hold short and the clearance (the radio line
# for the pilot only). e4t watches the roll and climb (altitude S/C, the client's smoothness, the gear fold, cargo, the
# rattle, frame dt); the host walks forward at 40 m up. Shots: roll (stat unit), rotate, lift-off, climb, gear up from
# outside, punch, the top. Then the run to the payout: NET.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE4; source mixed/m14_lib.sh >/dev/null 2>&1
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth'; sys.path.insert(0,p) if p not in sys.path else None" >/dev/null
Q="import importlib, e4t, e4look, e5look, e1t, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1t, e3t, e4t, e4look, e5look; importlib.reload(e4t); importlib.reload(e4look); importlib.reload(e5look)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
if [ "${SKIPGATE:-0}" != "1" ]; then
# the gate sky: puffs per view at 8 headings (server), then 2 shots
q "d.teleport('server', 560, -150, 0); d.teleport('client', -560, -150, 180)" 1.5
for y in -180 -135 -90 -45 0 45 90 135; do q "d.set_view('server', 14, $y)" 1.2; $B "@py|import e5look; e5look.log('HEADING $y'); e5look.puffs('server')" >/dev/null; sleep 0.4; done
q "d.set_view('server', 12, -90); d.set_view('client', 14, -150)" 3
cap14 e4_B_gate_sky_runway
q "d.set_view('server', 14, -10); d.set_view('client', 14, 170)" 3
cap14 e4_B_gate_sky_side
# the gear from outside, down (the server's view)
q "e4look.outcam('server', True)" 2.5
cap14 e4_D_gear_down
q "e4look.outcam('server', False)" 0.5
fi
# seats: client pilot, server starts the engines then to the hold by the docking station
q "d.teleport('client', 0, -2300, -90)" 0.6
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
q "e4t.run(600, 'walk')" 0.5
H=$(waitlog $K "Gibby Ground: holding short" 150 >/dev/null; mark); echo "HOLD $H"
cap14 e4_C1_holdshort$SFX
waitlog $H "Gibby Ground: cleared for takeoff" 15 >/dev/null; sleep 1.2
cap14 e4_C1_cleared$SFX
R=$(waitlog $K "Takeoff: throttle up" 90 >/dev/null; mark); echo "ROLL $R"
$B "server|stat unit"; sleep 4
cap14 e4_D_roll$SFX
$B "server|stat unit"
sleep 9; cap14 e4_D_rotate$SFX
waitlog $R "LIFT-OFF" 30 >/dev/null; sleep 0.8
cap14 e4_D_liftoff$SFX
sleep 2.0
q "e4look.outcam('server', True, (1000.0, -1300.0, -250.0), (1000.0, 0.0, -100.0))" 1.5
cap14 e4_D_gear_up$SFX
q "e4look.outcam('server', False)" 0.3
waitlog $R "the cloud deck (Punch)" 30 >/dev/null; sleep 0.3
cap14 e4_D_punch$SFX
waitlog $R "Takeoff done" 30 >/dev/null; sleep 0.5
cap14 e4_D_top$SFX
sleep 3; q "e4t.stop()" 0.5
if [ "${SKIPPAY:-0}" != "1" ]; then
waitlog $K "Arrival distance reached" 240 >/dev/null
waitlog $K "Phase.*Unload" 90 >/dev/null
sleep 2
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|MissionStatus"; sleep 0.8; $B "server|PayoutStatus"; sleep 1.5
fi
echo "== puffs"; tail -n +$M $LOG | grep -a "E5L\] \(HEADING\|PUFFS\)" | cut -c50-200 | paste - - | head -10
echo "== nav / gibby / PA / pax"; tail -n +$K $LOG | grep -a "\[Nav\] Takeoff\|\[Nav\] Taxi\|Gibby Ground\|\[PA\]\|Roll consequences\|\[Pax\]\|Rough\|Lost \|E4T\] \(STATE\|GEAR\|SUM\|STEP\|MARK\|RUN\|END\|ERR\|SEND\)\|E4L\]\|Landing gear" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -90
echo "== rows"; tail -n +$K $LOG | grep -a "E4T\] ROW" | cut -c40-330 | head -150
echo "== fees"; tail -n +$K $LOG | grep -a "NET\|Fee recorded\|Rating\|fee\|Fee\|dock" | grep -av "Bridge" | cut -c30-260 | head -30
echo "DONE $(mark)"

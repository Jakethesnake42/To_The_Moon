#!/bin/bash
# Earth launch E3/E5 look pass (2P PIE on Lvl_CargoRun already running): the field sky and puffs from the gate deck, the
# cockpit at the gate and mid-taxi (exposure greys against the E1 final shots), the white-out at WhiteAlpha 0.85 with the
# punch shell shown (windows white, cockpit not), ttm.GibbyGround status + clear at the hold short, and in space the
# Origin Earth shown ahead at RimStrength 1.0 and 0.5. Everything restored after (runtime only).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE3; source mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, e3t, e5look, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e3t, e5look; importlib.reload(e3t); importlib.reload(e5look)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
# the gate deck: the field sky and the high puffs
q "d.teleport('server', 560, -150, 0); d.teleport('client', -560, -150, 180)" 1.5
q "d.set_view('server', 14, -20); d.set_view('client', 14, -160)" 4
q "e5look.puffs('server'); e5look.puffs('client')" 0.5
cap14 e3_C_gate_sky
q "d.set_view('server', 14, 60); d.set_view('client', 14, 120)" 3
q "e5look.puffs('server'); e5look.puffs('client')" 0.5
cap14 e3_C_gate_sky2
# the cockpit at the gate (server seated, client standing at the windscreen)
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -58, -2620, -90)" 0.8
q "p.use('server', 'FD_PilotSeat')" 2
q "d.set_view('server', 0, -90)" 0.5
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', 55, -2700, -90); d.set_view('client', 8, -95)" 6
cap14 e3_C_cockpit_gate
# the white-out
q "e5look.whiteout(True, 0.85)" 3
cap14 e3_C_whiteout
q "d.set_view('client', -20, 150)" 2
cap14 e3_C_whiteout_cabin
q "e5look.restore_whiteout()" 2
cap14 e3_C_whiteout_off
# the taxi: client starts the engines, AUTO; shots mid-taxi; clear by hand at the hold short
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -95, -2700, -90)" 0.8
q "p.aim('client','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('client','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 0.5
q "d._lookers.clear(); d.teleport('client', 55, -2700, -90); d.set_view('client', -14, -85)" 0.5
q "e3t.run(200, None, False)" 0.5
waitlog $K "E3T\] ROW watch .* along 5[5-9]\.\|E3T\] ROW watch .* along 6[0-9]\." 90 >/dev/null
cap14 e3_C_cockpit_taxi
waitlog $K "Gibby Ground: holding short" 120 >/dev/null
$B "server|ttm.GibbyGround status"; sleep 0.2; $B "server|ttm.GibbyGround clear"; sleep 0.5; $B "server|ttm.GibbyGround status"; sleep 1.5
cap14 e3_C_debug_clear
waitlog $K "Taxi -> Ascent\|Taxi done" 120 >/dev/null; sleep 1; q "e3t.stop()" 0.5
waitlog $K "Phase.*Cruise\|Exterior: .*Space\|Exterior: .*space" 40 >/dev/null; sleep 6
q "d.set_view('server', -8, -90); d.set_view('client', -10, -90)" 1
q "e5look.earth(True, 1.0)" 3
cap14 e3_C_earth_rim10
q "e5look.earth(True, 0.5)" 3
cap14 e3_C_earth_rim05
q "e5look.earth(False)" 1
tail -n +$M $LOG | grep -a "E5L\]\|ttm.GibbyGround\|Gibby Ground\|Taxi done\|E3T\] \(RUN\|SUM\|END\|ERR\)" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -40
echo "DONE $(mark)"

#!/bin/bash
# Earth launch E5 look checks + the LaunchNow flash (2P PIE on Lvl_CargoRun already running, lag set). The host sits in the
# pilot seat (server shots: windshield boxes L:420,260,620,330 R:650,240,900,330). Shots to Saved/Shots/EarthE5/.
#  1. Gibby Field from the pilot seat at the gate (still bright, no tan).
#  2. LaunchNow from the gate with e5t watching: one white flash on both screens, then it fades and never sticks.
#  3. Right after the swap (R+13.5 frame): the Origin Earth where the game put it, both machines aim at it.
#  4. Cruise: centre pane with the glass shown and hidden (navy, blue highest, grey <= 40, within ~10 of hidden).
#  5. Cruise again later: the Earth (smaller, aft). 6. Docked at the depot: background dark.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE5; mkdir -p $S
M14SHOTS=$S; source mixed/m14_lib.sh >/dev/null 2>&1
PX="python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth/pxs.py"
px() { $PX $S/$1_server.png L:420,260,620,330 R:650,240,900,330 | sed "s/^/PX $1 /"; }
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
# the driver's key-up tick can be gone after a PIE restart (keys then stay held): release, clear, re-register
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, e4look, e5look, e5t, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e4look, e5look, e5t; importlib.reload(e5look); importlib.reload(e5t)" >/dev/null
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -58, -2620, -90)" 0.8
q "p.use('server', 'FD_PilotSeat')" 2
q "d.set_view('server', 0, -90)" 0.5
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', 55, -2700, -90); d.set_view('client', 5, -95)" 3
cap14 e5_B_field_gate; px e5_B_field_gate
q "e5t.run(200, 0.1)" 1
L=$(mark); $B "server|LaunchNow"
sleep 0.3; cap14 e5_C_launchnow_flash
sleep 1.2; cap14 e5_C_launchnow_fade
waitlog $L "Phase.*Cruise" 30 >/dev/null; sleep 1
q "e5look.aim_earth('server'); e5look.aim_earth('client')" 1.5
cap14 e5_B_earth_r135
q "d.set_view('server', 0, -90); d.set_view('client', 5, -95)" 4
cap14 e5_B_space_glass; px e5_B_space_glass
q "e4look.hide('FD_WindshieldGlass', True)" 2
cap14 e5_B_space_noglass; px e5_B_space_noglass
q "e4look.hide('FD_WindshieldGlass', False)" 1
q "e5t.stop()" 0.5
sleep 20
q "e5look.aim_earth('server'); e5look.aim_earth('client')" 1.5
cap14 e5_B_earth_cruise
q "d.set_view('server', 0, -90); d.set_view('client', 5, -95)" 1
waitlog $L "Phase 7/9" 150 >/dev/null; sleep 3
q "d.set_view('server', 0, -90); d.set_view('client', 5, -95)" 2
cap14 e5_B_docked; px e5_B_docked
echo "== log"; tail -n +$M $LOG | grep -a "E5T\] \(RUN\|EVENT\|POP\|CLEAR\|SUM\|ERR\)\|E5L\]\|\[Sky\]\|Phase [0-9]\|booster\|LaunchNow\|HIDE" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -60
echo "== rows"; tail -n +$L $LOG | grep -a "E5T\] ROW" | cut -c40-300 | head -40
echo "DONE $(mark)"

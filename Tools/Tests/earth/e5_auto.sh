#!/bin/bash
# Earth launch E5 2P AUTO launch (Lvl_CargoRun, 2P PIE running, lag set): the client flies (AUTO), the host stands on the
# flight deck behind the seats looking out of the windshield. e5t watches the white-out on both machines from the
# Punch to the top and the fade after the swap; stat unit on the climb and at the swap. Shots to Saved/Shots/EarthE5/.
# MODE=stall: at the line-up AUTO off, full throttle, S held from 74 m/s until the STALL, then let go (e4t 'after').
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE5; mkdir -p $S; M14SHOTS=$S; source mixed/m14_lib.sh >/dev/null 2>&1
SFX=${SFX:-}
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, e4t, e5t, e5look, e1t, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1t, e3t, e4t, e5t, e5look; importlib.reload(e4t); importlib.reload(e5t)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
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
q "d.teleport('server', 55, -2660, -90); d.set_view('server', 2, -92)" 0.8
q "d.set_view('client', 0, -90)" 0.3
if [ "${MODE:-auto}" = "stall" ]; then
  q "e4t.run(600, 'stall')" 0.5
fi
R=$(waitlog $K "Takeoff: throttle up" 150 >/dev/null; mark); echo "ROLL $R"
q "e5t.run(200, 0.1)" 0.5
waitlog $R "LIFT-OFF" 60 >/dev/null
$B "server|stat unit" "client|stat unit"; sleep 4
cap14 e5_C_climb_statunit$SFX
P=$(waitlog $R "cloud deck (Punch)\|STALL at" 60 >/dev/null; mark)
if [ "${MODE:-auto}" = "stall" ]; then q "e4t.stalled()" 0.1; sleep 0.6; cap14 e5_C_stall$SFX; waitlog $R "cloud deck (Punch)" 60 >/dev/null; fi
sleep 1.2; cap14 e5_C_white_mid$SFX
W=$(waitlog $R "The swap under the white-out" 60 >/dev/null; mark)
cap14 e5_C_white_swap$SFX
sleep 0.5; cap14 e5_C_white_fade$SFX
sleep 2.5; cap14 e5_C_after_swap$SFX
$B "server|stat none" "client|stat none"; sleep 1
waitlog $W "booster lights" 15 >/dev/null; sleep 6
q "e5t.stop(); e4t.stop()" 0.5
echo "== log"; tail -n +$K $LOG | grep -a "\[Nav\] Takeoff\|\[Sky\]\|booster\|Launch: \|E5T\] \(RUN\|EVENT\|POP\|CLEAR\|SUM\|ERR\)\|E4T\] \(STATE\|SUM\)\|STALL\|Phase [0-9]\|Ascent\|exposure" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -60
echo "== rows"; tail -n +$P $LOG | grep -a "E5T\] ROW" | cut -c40-300 | head -60
echo "== stat"; tail -n +$R $LOG | grep -a "Frame:\|Game:\|GPU:\|Draws\|stat unit" | grep -av Bridge | cut -c30-200 | head -6
echo "DONE $(mark)"

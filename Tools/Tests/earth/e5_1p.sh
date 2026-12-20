#!/bin/bash
# Earth launch E5 1P look recheck after the tag undo (Lvl_CargoRun, 1-window PIE running: listen server, 1 player).
# The host turns the launch key, stands behind the seats at (0,-2720) aimed at the windshield glass and rides the AUTO taxi and climb. Shots to Saved/Shots/EarthE5/
# (server only), plus docked at the depot (glass shown and hidden): the cabin at about 300 m in the climb (no fog wanted), Cruise through the centre pane with the glass
# shown and hidden (hidden: navy, blue highest, grey <= 40), and the log checked for the SkyLight/SkyAtmosphere warning.
# SFX= suffix for the shot names.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE5; mkdir -p $S; M14SHOTS=$S; source mixed/m14_lib.sh >/dev/null 2>&1
SFX=${SFX:-}
PX="python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth/pxs.py"
# boxes in fractions of the shot, standing at (0,-2720) aimed at the glass centre (+15 cm): two space patches above the console
px() { python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth/pxc.py $S/$1_server.png L:0.2,0.46,0.43,0.55 R:0.58,0.46,0.75,0.55 | sed "s/^/PX $1 /"; }
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, e4look, e4t, pf_driver as p, cargo_driver as d"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
aimg() { q "o,e=p.actor(d.pc('server'),'FD_WindshieldGlass').get_actor_bounds(False); d.look_at('server',(o.x,o.y,o.z+15))" 0.3; }
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
sleep 3
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 0, -2720, -90)" 0.8
aimg; sleep 1.5
cap14 e5_1P_taxi_fwd$SFX 2>/dev/null | grep SHOT; px e5_1P_taxi_fwd$SFX
R=$(waitlog $K "Takeoff: throttle up" 150 >/dev/null; mark); echo "ROLL $R"
waitlog $R "LIFT-OFF" 60 >/dev/null
# about 300 m: watch the altitude e4t reads
for i in $(seq 1 60); do $B '@py|import e4t, unreal; unreal.log("[ALT] %d" % (e4t._alt("server")[0] / 100))' >/dev/null; sleep 0.2; A=$(tail -n 40 $LOG | grep -a "\[ALT\] [0-9-]" | tail -1 | sed 's/.*\[ALT\] //' | tr -d '\r'); [ -n "$A" ] && [ "$A" -ge 280 ] 2>/dev/null && break; done
echo "ALT $A"
aimg; sleep 0.4
cap14 e5_1P_climb300_fwd$SFX 2>/dev/null | grep SHOT; px e5_1P_climb300_fwd$SFX
q "d.set_view('server', -5, 90)" 0.8
cap14 e5_1P_climb300_cabin$SFX 2>/dev/null | grep SHOT
W=$(waitlog $R "Phase.*Cruise" 90 >/dev/null; mark); sleep 6
aimg; sleep 2
cap14 e5_1P_space_glass$SFX 2>/dev/null | grep SHOT; px e5_1P_space_glass$SFX
q "e4look.hide('FD_WindshieldGlass', True)" 2
cap14 e5_1P_space_noglass$SFX 2>/dev/null | grep SHOT; px e5_1P_space_noglass$SFX
q "e4look.hide('FD_WindshieldGlass', False)" 1
waitlog $W "Phase 7/9" 150 >/dev/null; sleep 3
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 0, -2720, -90)" 0.8
aimg; sleep 2
cap14 e5_1P_docked_glass$SFX 2>/dev/null | grep SHOT; px e5_1P_docked_glass$SFX
q "e4look.hide('FD_WindshieldGlass', True)" 2
cap14 e5_1P_docked_noglass$SFX 2>/dev/null | grep SHOT; px e5_1P_docked_noglass$SFX
q "e4look.hide('FD_WindshieldGlass', False)" 1
echo "== log"; tail -n +$K $LOG | grep -a "\[Nav\] Takeoff\|Exterior: \|\[Sky\]\|Phase [0-9]\|SkyAtmosphere\|real-time capture" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -30
echo "== warn count since Cruise: $(tail -n +$W $LOG | grep -ac 'SkyAtmosphere component\|real-time capture')"
echo "DONE $(mark)"

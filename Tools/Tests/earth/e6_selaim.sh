#!/bin/bash
# Cockpit round 2 (selector aim + glints 0.04), Lvl_CargoRun, 1-window PIE (listen server, 1 player). Host in the pilot
# seat at the gate: the 125-ray fan over the selector (e6_selfan.py), a real E aimed at the selector (expect "[HullCam]
# Selector to"), the launch key still targeted from the seat ("Use begin ... BP_LaunchKey", a 0.2 s tap that can't
# complete the 1 s hold), shots for art; then LaunchNow and the port pane over space (glints vs clear glass).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE6; mkdir -p $S; M14SHOTS=$S; source mixed/m14_lib.sh >/dev/null 2>&1
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers','eva') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, e4look, f6d, pf_driver as p, cargo_driver as d, unreal"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
shot() { cap14 "$1" 2>/dev/null | grep SHOT; }
SEL="s=f6d.selector('server'); o,e=s.get_actor_bounds(False); d.look_at('server', (o.x, o.y, o.z), keep=True)"
MON="m=f6d.monitor('server'); c=[x for x in m.get_components_by_class(unreal.StaticMeshComponent) if x.get_name()=='MonitorMesh'][0]; o=c.get_socket_location('Screen'); d.look_at('server', (o.x, o.y, o.z), keep=True)"
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -58, -2620, -90)" 0.8
q "p.use('server', 'FD_PilotSeat')" 2.5
q "$SEL" 1.0
bash bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth/e6_selfan.py 30 | grep SELFAN | cut -c1-300
shot e6r2_selector_from_seat
K=$(mark)
q "d.key('server','E',0.2)" 1.5
q "f6d.log('KNOB %s | screen %s' % (f6d.knob('server'), str(f6d.cam_state('server')[:3])))" 0.3
q "$MON" 1.5; shot e6r2_hullvision_after_seat_turn
q "o=p.aim_point(d.pc('server'),'PF_LaunchKey'); d.look_at('server', (o.x, o.y, o.z), keep=True)" 1.0; shot e6r2_launchkey_from_seat
q "d.key('server','E',0.2)" 1.5
echo "== seat uses"; tail -n +$K $LOG | grep -a "Use begin\|Selector to\|KNOB\|refused" | grep -av "Bridge\]" | cut -c12-24,30-260
# for art: the selector on its post beside the TV, from the seat and from the pilot's shoulder
q "s=f6d.selector('server'); o=s.get_actor_location(); d.look_at('server', (o.x, o.y, o.z - 12), keep=True)" 1.0; shot e6r2_selector_post_seat
q "d.key('server','SpaceBar',0.2)" 1.5
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -100, -2690, -90)" 0.8
q "s=f6d.selector('server'); o=s.get_actor_location(); d.look_at('server', (o.x, o.y, o.z - 15), keep=True)" 1.0; shot e6r2_selector_post_standing
q "d.teleport('server', -58, -2620, -90)" 0.6
q "p.use('server', 'FD_PilotSeat')" 2.5
L=$(mark); $B "server|LaunchNow"
waitlog $L "Phase.*Cruise" 40 >/dev/null; sleep 6
q "d.look_at('server', (-175, -2860, 175), keep=True)" 1.5; shot e6r2_cruise_port_pane
q "e4look.hide('FD_WindshieldGlass', True)" 2; shot e6r2_cruise_port_pane_noglass
q "e4look.hide('FD_WindshieldGlass', False)" 1
q "d.set_view('server', -8, -90)" 1.5; shot e6r2_cruise_ahead
echo "DONE $(mark)"

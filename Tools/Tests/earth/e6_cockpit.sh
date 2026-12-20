#!/bin/bash
# Cockpit batch check (Jake 20 Dec + art Review 5 G1), Lvl_CargoRun, 1-window PIE (listen server, 1 player).
# Host in the pilot seat at the gate: both dash ends (glare-shield lip flush), the Hull-O-Vision on its block, the
# selector pod (aim + real Use from the seat, channel 1 DOOR), the monitor picture and the raw feed (exported RT).
# Then LaunchNow: Cruise, the port pane (glints vs clear glass), the DOCK screen at the docking station on arrival.
# Shots to Saved/Shots/EarthE6/ (server only).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE6; mkdir -p $S $S/feed; M14SHOTS=$S; source mixed/m14_lib.sh >/dev/null 2>&1
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers','eva') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, e4look, f6d, pf_driver as p, cargo_driver as d, unreal"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
shot() { cap14 "$1" 2>/dev/null | grep SHOT; }
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -58, -2620, -90)" 0.8
q "p.use('server', 'FD_PilotSeat')" 2.5
q "d.set_view('server', -8, -90)" 1; shot e6_pilot_ahead
q "d.look_at('server', (-175, -2805, 140), keep=True)" 1; shot e6_dash_left_end
q "d.look_at('server', (130, -2805, 140), keep=True)" 1; shot e6_dash_right_end
q "m=f6d.monitor('server'); o,e=m.get_actor_bounds(False); d.look_at('server', (o.x, o.y, o.z), keep=True)" 1; shot e6_hullvision_from_seat
q "s=f6d.selector('server'); o=s.get_actor_location(); d.look_at('server', (o.x, o.y, o.z), keep=True)" 1; shot e6_selector_from_seat
K=$(mark)
for i in 1 2; do
  q "p.use('server','FD_HullCamSelector')" 0.5
  q "f6d.log('KNOB %s | screen %s' % (f6d.knob('server'), str(f6d.cam_state('server')[:3])))" 1.5
done
q "f6d.log('KNOB %s | screen %s' % (f6d.knob('server'), str(f6d.cam_state('server')[:3])))" 0.5
q "m=f6d.monitor('server'); o,e=m.get_actor_bounds(False); d.look_at('server', (o.x, o.y, o.z), keep=True)" 1.5; shot e6_hullvision_channel
q "f6d.feed_png('server', 'e6_feed_channel', folder='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE6/feed')" 1
echo "== selector"; tail -n +$K $LOG | grep -a "Selector to\|Use begin\|refused\|KNOB\|FEED\|leave\|left the seat\|PilotSeat" | grep -av "Bridge\]" | cut -c12-24,30-260
L=$(mark); $B "server|LaunchNow"
waitlog $L "Phase.*Cruise" 40 >/dev/null; sleep 6
q "d.set_view('server', -8, -90)" 1.5; shot e6_cruise_ahead
q "d.look_at('server', (-175, -2860, 175), keep=True)" 1.5; shot e6_cruise_port_pane
q "e4look.hide('FD_WindshieldGlass', True)" 2; shot e6_cruise_port_pane_noglass
q "e4look.hide('FD_WindshieldGlass', False)" 1
waitlog $L "Phase 6/9" 120 >/dev/null; sleep 2
q "a=p.actor(d.pc('server'),'DK_DockingStation'); f6d.log('DOCKST at %s rot %s' % (a.get_actor_location(), a.get_actor_rotation()))" 0.5
# out of the seat (Space), back through the cockpit door, then stand aft of the docking station panel (DK_DockingStation
# at (152,-1625), its face toward -Y) and look at the panel's screen
q "d.key('server','SpaceBar',0.2)" 1.5
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 120, -1740, 90)" 0.8
q "d.look_at('server', (152, -1632, 178), keep=True)" 1.5; shot e6_dock_screen
q "d.look_at('server', (152, -1632, 150), keep=True)" 1.0; shot e6_dock_station
sleep 8; q "d.look_at('server', (152, -1632, 178), keep=True)" 1.0; shot e6_dock_screen_later
echo "== log"; tail -n +$M $LOG | grep -a "DOCKST\|Phase [0-9]\|\[HullCam\]" | grep -av "Bridge\]" | sed 's/<Struct .[A-Za-z]*. ([0-9a-fx]*)//g' | cut -c12-24,30-300 | tail -20
echo "DONE $(mark)"

#!/bin/bash
# Earth launch E6 case E: the Hull-O-Vision feed's cost (Lvl_CargoRun, 2P PIE running). stat unit + stat gpu on the host
# (all PIE worlds render in one editor process, so GPU time is the sum of every window and capture).
# Part 1: the host in the pilot seat (the cockpit monitor captures on the host's machine); at the gate (knob) and in Cruise with the
# client outside (EvaOut: the monitor turns on): 1 capture with ttm.HullCam.Shadows 1 and 0; then the host walks aft
# out of the monitor's range: 0 captures. Part 2, the back-in (DockAuto clean): the client at the docking station (its
# DOCK feed captures on the client's machine), the host seated turns the selector knob (the monitor on for 20 s):
# 2 captures with Shadows 1 and 0, then the knob times out: 1 capture (DOCK only). Shots EarthE6/e6E_*.
# Part 1 runs at the gate (Boarding is untimed; the Cruise leg is a fixed 45 s even at throttle 0): the host seated,
# the monitor kept on by a knob turn every few seconds (KnobOnSeconds 20). Only `stat gpu` is shown (Queue Total).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1; source earth/e6_lib.sh
e6pre
SEL="s=f6d.selector('server'); o,e=s.get_actor_bounds(False); d.look_at('server', (o.x, o.y, o.z), keep=True)"
MON="m=f6d.monitor('server'); c=[x for x in m.get_components_by_class(unreal.StaticMeshComponent) if x.get_name()=='MonitorMesh'][0]; o=c.get_socket_location('Screen'); d.look_at('server', (o.x, o.y, o.z), keep=True)"
cams() { q "f6d.log('CAMS $1 | cockpit monitor S %s | C %s' % (f6d.cam_state('server')[:3], f6d.cam_state('client')[:3]))" 0.3; }
meas() { sleep ${2:-5}; cap4 e6E_$1; cams $1; }
M=$(mark); echo "MARK $M"
knob() { q "$SEL" 0.8; q "d.key('server','E',0.2)" 1.0; q "$MON" 0.5; }
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1000,90)" 1
$B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -58, -2620, -90)" 0.8
q "p.use('server', 'FD_PilotSeat')" 2.5
$B "server|ttm.HullCam.Shadows 1" >/dev/null; $B "server|stat gpu" >/dev/null
knob; meas p1gate_1cap_shadows1 6
$B "server|ttm.HullCam.Shadows 0" >/dev/null; knob; meas p1gate_1cap_shadows0 6
$B "server|ttm.HullCam.Shadows 1" >/dev/null; knob; meas p1gate_1cap_shadows1_again 6
sleep 16; meas p1gate_0cap_knob_timed_out 3
L=$(mark); $B "server|LaunchNow"
waitlog $L "Phase 4/9: Cruise" 40 >/dev/null; sleep 2
$B "client|EvaOut"; sleep 3; q "$MON" 0.5
meas p1cruise_1cap_outside_shadows1 5
$B "server|ttm.HullCam.Shadows 0" >/dev/null; meas p1cruise_1cap_outside_shadows0 5
$B "server|ttm.HullCam.Shadows 1" >/dev/null
$B "client|EvaIn"; sleep 1
q "d.teleport('client', 0, -1300, -90)" 0.5; q "d.teleport('client', 120, -1740, 90); d.look_at('client', (152,-1632,178), keep=True)" 0.5
A=$(mark); waitlog $L "Arrival distance reached" 90 >/dev/null; $B "server|DockAuto clean"
waitlog $A "Phase Turnaround -> BackIn" 90 >/dev/null; echo "BACKIN $(mark)"; sleep 2
knob; meas p2_2cap_shadows1 4
$B "server|ttm.HullCam.Shadows 0" >/dev/null; meas p2_2cap_shadows0 4
$B "server|ttm.HullCam.Shadows 1" >/dev/null
sleep 12; meas p2_1cap_dock_only 3
waitlog $A "Docking: LATCHED" 60 >/dev/null; sleep 6; meas p2_docked_0cap 3
$B "server|stat none" >/dev/null
echo "== log"; tail -n +$M $LOG | grep -a "CAMS\|HullCam\]\|Selector to\|EvaOut:\|LATCHED\|Turnaround\|Arrival distance\|Error" | grep -av "Bridge\]" | cut -c12-24,30-300 | head -40
echo "DONE $(mark)"

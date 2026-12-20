#!/bin/bash
# Earth launch E1+E2 checks A and B (2P PIE on Lvl_CargoRun, PIE already running, lag set by the caller): a cargo run
# boarded as usual, the door left open, the client on the gate deck outside; the host holds the launch key ("Start
# engines"); off-block; AUTO taxi tracked on both machines (e1.track) to the line-up and the takeoff; the door pop in
# Cruise. Shots to Saved/Shots/EarthE1 (SFX suffix).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE1; source mixed/m14_lib.sh >/dev/null 2>&1
Q="import e1t as e1, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1t as e1; importlib.reload(e1)" >/dev/null
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]\|Cmd:" | cut -c12-24,30-330; }
SFX=${SFX:-}
M=$(mark); echo "MARK $M"
$B "server|ttm.Ground.Debug 1"; sleep 0.3
$B "server|MissionStart Cargo"; sleep 1.5
q "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2
# the checks done as usual (PreflightAllDone: door shut and latched, gyro, hose, straps, cart, belts), then the client
# unlatches and opens the rear door (the Door check armed), signs all
$B "server|PreflightAllDone"; sleep 1.5
q "p.go('client','PF_DoorLatch')" 0.8
q "p.use('client','PF_DoorLatch',1.8)" 2.6
q "p.use('client','PF_DoorButton_Inside',0.2)" 3
$B "server|CheckSign All"; sleep 1
$B "server|LaunchStatus" "server|ChecklistStatus"; sleep 1
since $M "Launch sequence:\|Door\|door\|CARGO DOOR\|latch" | tail -8
# the client walks out onto the gate deck; the host goes to the key and looks at it (its prompt)
q "d._lookers.clear(); d.teleport('client', 150, 400, -90); d.set_view('client', -5, -90)" 1
q "d.teleport('server', 0, -2300, -90)" 0.8
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
cap14 e1_A_key_prompt${SFX}
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
$B "@py|import e1t as e1; e1.track(${TRACK:-75}, 'taxi', 1.0)"; sleep 0.2
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 2.5
$B "server|LaunchStatus" "server|MissionStatus" "server|ttm.Taxi status"; sleep 1
q "e1.vis('server','A'); e1.vis('client','A')" 1
q "e1.log('CLIENT at %s' % d.server_pawn('client').get_actor_location())" 0.5
since $K "Off-block\|off-block\|Baggage tug\|baggage tug\|shuts\|shut by\|Launch sequence:\|exterior\|Exterior\|pawn wall\|Pawn wall\|CLIENT at\|VIS A\|Phase \|Taxi\|taxi" | grep -av "\[E1\] T " | head -40
cap14 e1_A_offblock${SFX}
# the host to the pilot's view (cockpit), client in the hold looking at the crates
q "d._lookers.clear(); d.teleport('client', 0, -1500, -90); d.set_view('client', -10, -90)" 1
q "d.teleport('server', 0, -2550, -90); d.set_view('server', -8, -90)" 4
cap14 e1_E_cockpit_taxi${SFX}
waitlog $K "HoldShort\|hold short\|Hold short\|holding short\|stopped at the bar\|at the bar" 60 >/dev/null; sleep 1.5
cap14 e1_E_hold_short${SFX}
$B "server|ttm.Taxi status"; sleep 0.5
waitlog $K "step Ascent\|Ascent\|took off\|Took off\|Takeoff\|takeoff" 90 >/dev/null
cap14 e1_E_lined_up${SFX}
$B "server|stat unit" ; sleep 2; cap14 e1_B_statunit${SFX}; $B "server|stat unit"
sleep 2; $B "server|LaunchStatus"; sleep 1
waitlog $K "Phase.*Cruise\|Cruise leg" 60 >/dev/null; C=$(mark); echo "CRUISE"
waitlog $C "pop\|Pop" 20 >/dev/null; sleep 1
since $K "\[E1\] T \|SUM\|Ascent\|ascent\|took off\|Took off\|exterior\|shake\|Shake\|Phase \|pop\|Pop\|Fee recorded\|hold short\|Hold short\|clear\|Launch sequence:\|TRACK" | head -120
echo "DONE $(mark)"

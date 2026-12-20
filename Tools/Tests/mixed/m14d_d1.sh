#!/bin/bash
# Stage 14d check D part 1 (2P PIE, Lvl_PassengerRun, Mixed): the tuba case (25 kg, COM (-15,0,32), hold stiffness x0.3,
# damping x0.4): one player lifts it and carries it (walk, turn, stop): the wobble should show but not flail. Then
# dropped loose and pushed, it rolls.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; mkdir -p $M14SHOTS
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, m14d, cargo_driver as d; importlib.reload(m14d)"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
X=${X:--320}; Y=${Y:--200}   # open deck: carry along +X, clear of the rear door (y -415) and the departure board
M=$(mark); $B "server|MissionStart Mixed"; sleep 2; $B "server|Oversize Tuba"; sleep 1.5; $B "server|PaxAboard All"; sleep 1.5
q "d.teleport('client', -250, 300, -90)" 0.5
q "m14d.place('Tuba', $X, $Y, ${LEANZ:-36}, 0, ${LEAN:-0})" 2.5; q "m14d.ov('pre')" 0.8; since $M "OV pre Tuba server" | sed -E 's/ tag \[.*//'
S=$(mark); q "m14d.aim('server', 'Tuba', 'Grip', 70)" 0.6; q "d.key('server','LeftMouseButton')" 2
since $S "\[Grab\]" | cut -c1-200
q "m14d.watch('Tuba', 11, 'carry', 0.2)" 0.2
q "d.set_view('server', 0, 0); d.walk('server', $X+250, $Y+40, timeout=2.5)" 1.2; cap14 m14d_D_tuba_carry${SFX:-}; sleep 3
q "d.turn('server', 180, ${TURN:-0.8})" 1.2; q "d.walk('server', ${BX:-$X+50}, ${BY:-$Y+40}, timeout=3)" 3.3
sleep 1.5; q "m14d.tilt_report('carry')" 1; since $S "WATCH carry done\|TILTREP" | cut -c1-220
q "m14d.spin('Tuba', 3.5, 'drop')" 0.1; q "d.key('server','LeftMouseButton')" 4
q "m14d.spin('Tuba', 4, 'push'); m14d.push('Tuba', 250, 0, 0)" 4.5
since $S "SPIN\|PUSH\|dropped\|slipped\|HARD IMPACT\|OversizeTuba.*toppled" | cut -c1-200
q "m14d.ov('rolled')" 1; since $S "OV rolled Tuba server" | sed -E 's/ tag \[.*//'
echo "DONE $(mark)"

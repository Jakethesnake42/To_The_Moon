#!/bin/bash
# Stage 14d check C part 1 (2P PIE, Lvl_PassengerRun, Mixed): the canoe (35 kg, two-person lift) on the deck, lying along
# the ship: one player alone drags it; one at each end lifts it; the two carry it end-first through the rear door
# (opening x -90..90 at y -415) into the hold.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; mkdir -p $M14SHOTS
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, m14d, cargo_driver as d; importlib.reload(m14d)"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
X=${X:-0}; Y=${Y:-150}
M=$(mark); $B "server|MissionStart Mixed"; sleep 2; $B "server|Oversize Canoe"; sleep 1.5; $B "server|PaxAboard All"; sleep 1.5   # passengers board through the same door
q "import m14probe; m14probe.place('L-01', 300, 100, 40); m14probe.place('L-02', 300, 20, 40)" 1   # bags off the carry line
q "m14d.place('Canoe', $X, $Y, 36, 90)" 2.5
q "m14d.ends('Canoe')" 0.5
F=$(tail -n +$M $LOG | grep -a "ENDS Canoe" | tail -1 | sed -E 's/.*front ([A-Za-z_]+) rear ([A-Za-z_]+).*/\1/'); R=$(tail -n +$M $LOG | grep -a "ENDS Canoe" | tail -1 | sed -E 's/.*rear ([A-Za-z_]+).*/\1/')
since $M "is now\|PLACE\|ENDS"
S=$(mark); q "m14d.aim('server', 'Canoe', '$R', 70)" 0.6; q "d.key('server','LeftMouseButton')" 2
since $S "\[Grab\]" | cut -c1-200
q "m14d.watch('Canoe', 2.5, 'solo', 0.5)" 0.2; q "d.walk('server', $X, $Y+400, timeout=2, backwards=True)" 2.8; since $S "WATCH solo done"
q "d.key('server','LeftMouseButton')" 1.2; q "m14d.place('Canoe', $X, $Y, 36, 90)" 2.5
T=$(mark); q "m14d.aim('server', 'Canoe', '$R', 60)" 0.6; q "d.key('server','LeftMouseButton')" 1.5
q "m14d.aim('client', 'Canoe', '$F', 60)" 0.6; q "d.key('client','LeftMouseButton')" 2
since $T "\[Grab\]" | cut -c1-200
q "m14d.watch('Canoe', 11, 'door', 0.5)" 0.3; q "d.set_view('client', 0, 270); d.set_view('server', 0, 270); m14d.carry_in('Canoe', speed=${SPEED:-1.0})" 4.5
sleep ${SHOTAT:-0}; cap14 m14d_C_canoe_door; sleep 6.5
since $T "W door\|WATCH door done\|snagged\|dropped\|slipped\|HARD IMPACT" | cut -c1-200
q "d.key('server','LeftMouseButton'); d.key('client','LeftMouseButton')" 2
q "m14d.ov('in')" 1; since $T "OV in Canoe server" | sed -E 's/ tag \[.*//'
echo "DONE $(mark)"

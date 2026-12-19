#!/bin/bash
# Stage 14c review add-on (dae9ccc): Vandersnoot blown out while he is at his crate. Mixed run, C-03 strapped at L3, Cruise
# held at zero throttle, sign off, PaxFret P-02; once he is by his crate the client seals the inner door from the cabin and
# the host pulls the Express Disembarkation lever (ACTION=lever, default) or fires EventBlowout (ACTION=event). If the
# lever is refused, EventBlowout follows. Expect: the CheckCrate bubble gone on both machines and the trip-ended line.
# 2P PIE in Lvl_PassengerRun, already started. Shots m14c_blow_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14c; source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage12/s12_lib.sh >/dev/null 2>&1; loads12 >/dev/null 2>&1
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
q() { $B "@py|$PQ; $1" >/dev/null; sleep ${2:-0.6}; }
pz() { $B "@py|import cargo_driver as d, pf_driver as p, px, s12; $1" >/dev/null; sleep ${2:-0.8}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-260; }
mood2() { pz "s12.mood('$1', ['P-02'])" 1; tail -n +$(( $(mark) - 30 )) $LOG | grep -a "P-02 (" | tail -2 | sed 's/.*P-02/P-02/' | cut -c1-200; }
M=$(mark); echo "MARK $M ACTION ${ACTION:-lever}"
$B "server|EventBlowoutRoll off" "server|NavField off"; $B "server|MissionStart Mixed"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
q "m14probe.place('C-03', 0, -1480, 40)" 3
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; echo "CRUISE"; $B "server|NavFuel 100"; sleep 0.5
# (Cruise on AUTO: a zero-throttle hold drifts into the lane walls)
$B "server|SeatBeltSign off"; sleep 1; F=$(mark); $B "server|PaxFret P-02"; sleep 1
waitlog $F "Oh, my poor crate" 60 >/dev/null && echo "AT CRATE" || echo "NOT AT CRATE"; sleep 2
mood2 before
py "d.teleport('client', 0, -1730, 90)"; sleep 0.6; py "p.use('client','EVA_Wheel_Hold', 2.4)"; sleep 3.4
py "d.teleport('client', -90, -1900, 60)"; sleep 0.4
py "d._lookers.clear(); d.teleport('server', 110, -1745, 90)"; sleep 1; py "d.look_at('server', (86,-1647,282), True)"; sleep 0.8
L=$(mark)
if [ "${ACTION:-lever}" = "lever" ]; then
  $B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs'; sys.path.insert(0,p) if p not in sys.path else None; import f5; f5.press('server','E',2.4,0.25)" >/dev/null; sleep 0.5; waitlog $L "Express Disembarkation lever by" 6 >/dev/null && echo "PULLED" || { echo "LEVER NOT PULLED"; since $L "refus\|UNSUITED\|lever" | head -4; ACTION=event; }
fi
if [ "${ACTION}" = "event" ]; then L2=$(mark); $B "server|EventBlowout"; waitlog $L2 "Draft started" 12 >/dev/null && echo "EVENT" || echo "NO DRAFT"; fi
if [ "${ACTION}" = "pop" ]; then L2=$(mark); $B "server|DoorPop"; waitlog $L2 "Draft started" 12 >/dev/null && echo "POP" || echo "NO DRAFT"; fi
sleep 8
since $L "Vandersnoot\|C-03\|Draft\|Lost\|lost\|outside\|overboard\|refus\|UNSUITED" | grep -av "mood -\|mood +" | head -24
mood2 after
pz "d._lookers.clear(); px.face('server', 'P-02', 200); px.face('client', 'P-02', 260)" 1.5; cap14 m14c_blow_after
$B "server|PaxStatus"; sleep 1; since $L "PaxStatus:   P-02" | sed 's/.*PaxStatus: *//' | head -1
echo "DONE $(mark)"

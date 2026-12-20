#!/bin/bash
# Stage 14d check A (2P PIE, Lvl_PassengerRun): the oversize item rolled for a Mixed run shows on both machines with its
# OVERSIZE tag, the others hidden; Oversize <X> swaps it live (a shot of each); a Passenger run hides all three.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; mkdir -p $M14SHOTS
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, m14d, cargo_driver as d; importlib.reload(m14d)"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
M=$(mark); $B "server|MissionStart Mixed"; sleep 2.5
since $M "Oversize luggage this run"
q "m14d.ov('mixed')" 1; since $M "OV mixed"
for K in Tuba Clock Canoe; do
  S=$(mark); $B "server|Oversize $K"; sleep 2; since $S "Oversize\|O-01" | head -3
  q "m14d.ov('$K')" 1; since $S "OV $K" | grep -a "$K "
  q "m14d.look('$K', 120, 0)" 1.5; since $S "LOOK $K"; cap14 m14d_A_${K}_tag
done
P=$(mark); $B "server|MissionStart Passenger"; sleep 2.5; q "m14d.ov('passenger')" 1; since $P "OV passenger\|Oversize"
echo "DONE $(mark)"

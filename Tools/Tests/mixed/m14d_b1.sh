#!/bin/bash
# Stage 14d check B part 1 (2P PIE, Lvl_PassengerRun, Mixed): the grandfather clock (70 kg, two-person lift) on the deck:
# one player alone gets a drag (or a refusal), two on Grip_L / Grip_R lift it, and neither can jump while lifting.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; mkdir -p $M14SHOTS
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, m14d, cargo_driver as d; importlib.reload(m14d)"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
X=${X:--100}; Y=${Y:-250}
M=$(mark); $B "server|MissionStart Mixed"; sleep 2; $B "server|Oversize Clock"; sleep 1.5
q "m14d.place('Clock', $X, $Y, 36, 0)" 2.5
since $M "Oversize luggage this run\|is now\|PLACE"
S=$(mark); q "m14d.aim('server', 'Clock', 'Grip_L', 70)" 0.6; q "d.key('server','LeftMouseButton')" 2
q "m14d.ov('solo')" 1; since $S "\[Grab\]\|AIM\|OV solo Clock server" | cut -c1-260
q "m14d.watch('Clock', 3, 'solo')" 0.3; q "d.walk('server', $X+300, $Y, timeout=2, backwards=True)" 3
since $S "WATCH solo done\|W solo 2" | tail -2
cap14 m14d_B_clock_solo
q "d.key('server','LeftMouseButton')" 1.2; q "m14d.place('Clock', $X, $Y, 36, 0)" 2.5
T=$(mark); q "m14d.aim('server', 'Clock', 'Grip_L', 70)" 0.6; q "d.key('server','LeftMouseButton')" 1.5; q "m14d.aim('client', 'Clock', 'Grip_R', 70)" 0.6; q "d.key('client','LeftMouseButton')" 2
since $T "\[Grab\]\|AIM" | cut -c1-260
q "m14d.watch('Clock', 6, 'pair', 0.5)" 0.8; q "d.key('server','SpaceBar'); d.key('client','SpaceBar')" 1.5; cap14 m14d_B_clock_pairlift
q "[d.walk(w, d.server_pawn(w).get_actor_location().x, d.server_pawn(w).get_actor_location().y - 150, timeout=2.5) for w in ('server', 'client')]" 3.5
since $T "WATCH pair done\|W pair [0-9]\|key down Space\|jump" | cut -c1-200
J=$(mark); q "m14d.watch('Clock', 2, 'free')" 0.2; q "d.key('server','LeftMouseButton'); d.key('client','LeftMouseButton')" 1.2; q "d.key('server','SpaceBar')" 2; q "m14d.ov('end')" 1; since $J "OV end Clock"
since $J "WATCH free done\|\[Grab\]" | cut -c1-200
echo "DONE $(mark)"

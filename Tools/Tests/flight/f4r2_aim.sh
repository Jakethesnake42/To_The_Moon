#!/bin/bash
# F4 round 2 NavRock aim (passenger run, field off, god mode): AUTO off at ~68 m/s (lever 0.175) and ~200 m/s (lever 1.0),
# NavRock small 0 0 5 (Nose: light < 150 m/s, HEAVY >= 150) and small 9 0 5 (near miss) at each; then AUTO recovery after a
# small yaw nudge (NavInput yaw $NUDGE for 1.5 s) with NavRock small 0 0 5. Usage: [ORDER="steady fast slow recover"]
# f4r2_aim.sh [lag ms] [loss %] [nudge]   (steady = AUTO at 120 m/s, rocks 0 0 5 and 9 0 5;
# fast2 / slow2 = 8 s after AUTO off, before the drift reaches the lane wall, rocks 0 0 3 and 9 0 3)
cd $(dirname $0); source f4r2_lib.sh
LAG=${1:-0}; LOSS=${2:-0}; NUDGE=${3:-0.3}
bash ../net_lag.sh $LAG $LOSS
bash f4r2_launch.sh off Passenger
M=$(mark)
$B "server|NavFieldGod on"; py "f4.fx_on('NS_RockShatter', 150)"
rock() { local m=$(mark); $B "server|NavStatus server" "server|NavRock $1"; waitlog $m "HIT: \|Near miss\|cleared" 9 >/dev/null; sleep 1.2; }
slow() { $B "server|NavAuto off" "server|NavInput 0 0 0 0.175"; sleep 20; rock "small 0 0 5"; rock "small 0 0 2"; rock "small 9 0 5"; }
fast() { $B "server|NavAuto off" "server|NavInput 0 0 0 1.0"; sleep 12; rock "small 0 0 5"; rock "small 0 0 2"; rock "small 9 0 5"; }
steady() { $B "server|NavInput off" "server|NavAuto on"; sleep ${1:-1}; rock "small 0 0 5"; rock "small 0 0 2"; rock "small 9 0 5"; }
# recover10: twice (yaw nudge, AUTO on, then 5 x NavRock small 0 0 2 while AUTO steers back) = 10 rocks in recovery
recover10() { for n in 1 2; do $B "server|NavAuto off" "server|NavInput 0 $NUDGE 0 0.5"; sleep 1.5; $B "server|NavInput off" "server|NavAuto on"; sleep 0.5; for r in 1 2 3 4 5; do rock "small 0 0 2"; done; done; }
recover() { $B "server|NavAuto off" "server|NavInput 0 0 0 0.5"; sleep 1; $B "server|NavInput 0 $NUDGE 0 0.5"; sleep 1.5; $B "server|NavInput off" "server|NavAuto on"; sleep 1; rock "small 0 0 5"; }
fast2() { $B "server|NavAuto off" "server|NavInput 0 0 0 1.0"; sleep 8; rock "small 0 0 3"; rock "small 9 0 3"; $B "server|NavInput off" "server|NavAuto on"; sleep 18; }
slow2() { $B "server|NavAuto off" "server|NavInput 0 0 0 0.175"; sleep 8; rock "small 0 0 3"; rock "small 9 0 3"; $B "server|NavInput off" "server|NavAuto on"; sleep 2; }
for step in ${ORDER:-slow fast recover}; do $step; done
since $M "steer clamp\|NavStatus: Nav \|Debug: NavRock\|re-aimed\|HIT: \|Near miss\|cleared\|FX NS_Rock\|NavAuto\|NavInput" | cut -c30-270

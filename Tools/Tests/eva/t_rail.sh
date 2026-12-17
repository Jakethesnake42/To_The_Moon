#!/bin/bash
# F6a rail + puffs (client outside): grab at the hatch, climb fore along the port flank, lean, the X 430 junction, push off,
# six puffs then a seventh, refill after 10 s. Screenshots t6_*. Usage: t_rail.sh [tag]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/eva_lib.sh
T=${1:-rail}
goout
M=$(mark); echo "MARK $M"
py "f6.mon(40,0.5,'$T'); d.key('client','LeftMouseButton',16.0)"; sleep 1.2
py "d.set_view('client',-10,-90)"; sleep 0.3
py "d.key('client','W',4.0)"; sleep 2; cap6 ${T}_climb; sleep 2.5
py "d.key('client','A',1.0)"; sleep 1.3; cap6 ${T}_lean; py "d.key('client','D',1.0)"; sleep 1.3
py "d.set_view('client',-10,90); d.key('client','W',3.0)"; sleep 3.5
py "d.set_view('client',0,0)"; sleep 0.3; py "d.key('client','SpaceBar',0.2)"; sleep 0.8; cap6 ${T}_pushoff; sleep 3
# puffs: seven quick taps on Jump (6 per 10 s suited)
for i in 1 2 3 4 5 6 7; do py "d.key('client','SpaceBar',0.12)"; sleep 0.45; done
sleep 0.5; cap6 ${T}_puffs; $B "client|EvaStatus"; sleep 11; $B "client|EvaStatus"; py "d.key('client','SpaceBar',0.12)"; sleep 1.5
since $M "EVA\]\|MON $T client\|wall\|Wall\|Error for\|Puff\|puff" | grep -v "Bridge\|MON $T |" | cut -c30-260 | head -60
echo "CORR $(corr $M)"

#!/bin/bash
# F1 test F: the seated client leaves with Space, stands at the seat's left (ExitPoint), then walks aft and grabs C-02.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
P="$P, ar"
M=$(mark); echo "MARK $M"
py "d.key('client','SpaceBar',hold=0.2)"; sleep 1.5
py "d.dump('afterleave')"; sleep 1
py "d.walk('client',-60,-1150)"; sleep 4
py "d.dump('walked')"; sleep 0.5
$B "@py|$P; ar.approach('client','C-02',110)"; sleep 1.0; $B "@py|$P; d.look_at('client','C-02',keep=True)"; sleep 0.5
$B "@py|$P; d.key('client','LeftMouseButton')"; sleep 1.0; $B "@py|$P; d._lookers.pop('client',None)"
$B "@py|$P; d.key('client','LeftMouseButton')"; sleep 1.0
since $M "\[Deck\]\|leaves\|DUMP\|client .*pos\|Grab\]\|Drive\] client" | cut -c30-260 | head -30
echo "CORR $(corr $M)"

#!/bin/bash
# physics-netcode: NavRock hits name the right part; NavFieldShow capsules sit on the hull and the moved pods.
# Manual Cruise (RUN=Passenger on the passenger level). Host outside (EvaOut, reel 2) parked like e_pods for the shot.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt
M=$(mark); echo "MARK $M"
$B "server|NavFieldShow on" "client|NavFieldShow on"; sleep 1
$B "server|EvaOut"; sleep 1.5; py "f6.put_pawn('server',-700,-150,60); d.look_at('server',(-310.0,-450.0,50.0))"; sleep 1; capl t12_fieldshow_pods
py "f6.put_pawn('server',600,-1200,500); d.look_at('server',(0.0,-1400.0,150.0))"; sleep 1; capl t12_fieldshow_side
$B "server|EvaIn"; sleep 1.5; py "d.teleport('server',60,-1720,-90)"; sleep 0.5
$B "server|NavFieldShow off" "client|NavFieldShow off"
for r in "nose 0 0" "podP -3.1 -1.8" "podS 3.1 -1.8" "antenna 0 3.2" "cabinP -2.6 0.2" "wingS 5.5 -1.2"; do
  set -- $r; echo "ROCK $1 $(mark)"; $B "server|NavRock small $2 $3 2.5"; waitlog $(mark) "HIT:\|passed\|miss" 8; sleep 2
done
since $M "NavRock:\|HIT:\|Near miss\|passed\|ROCK " | grep -v Bridge | cut -c30-300
echo "CORR $(corr $M)"

#!/bin/bash
# F6a B2 + puff FX (manual Cruise, lag on): client EvaOut and parked aft of the door facing away; the host, suited, stands
# in the open doorway watching. 3 taps -> puffs left on both machines' EvaStatus; capture the puff on the host screen;
# then 4 more (7 total: the 7th refused) -> 0/6 on both; refill after 10 s.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt
M=$(mark); echo "MARK $M"
$B "client|EvaOut"; sleep 1.5; $B "server|EvaSuit"; sleep 1
py "d.teleport('server',0,-470,90)"; sleep 1
py "f6.put_pawn('client',0,150,170); d.set_view('client',0,90)"; sleep 1.5
py "d.look_at('server',(0.0,250.0,170.0))"; sleep 0.5
st() { $B "server|EvaStatus" "client|EvaStatus"; sleep 1.2; }
echo "P0 $(mark)"; st
echo "P3 $(mark)"; for i in 1 2 3; do py "d.key('client','SpaceBar',0.12)"; sleep 0.2; [ $i = 3 ] && capl t7_puff_fx; sleep 0.3; py "d.look_at('server',d.server_pawn('client').get_actor_location())"; done
sleep 0.5; st
echo "P7 $(mark)"; for i in 4 5 6 7; do py "d.key('client','SpaceBar',0.12)"; sleep 0.5; done
sleep 0.8; st
echo "REFILL $(mark)"; sleep 10; st
since $M "puffs [0-9]\|^P[037]\|REFILL" | grep -v Bridge | grep "ThePower\|^P\|REFILL" | sed 's/.*Display: //' | cut -c1-200
echo "CORR $(corr $M)"

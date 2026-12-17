#!/bin/bash
# Tether, new layout (manual Cruise): client EvaOut on reel 1; host EvaOut on reel 2, parked aft of the door looking at it.
# W1 client straight aft of the door; W2 client beside the hull forward of the door plane (port, high): the line must wrap
# over the door rim (B1: never through the hull); A1: the client's own view has no band. lt.cable traces each machine's
# cable against the hull. EvaStatus gives the line length along the path.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt
M=$(mark); echo "MARK $M"
$B "client|EvaOut"; sleep 1.5; $B "server|EvaOut"; sleep 1.5
py "f6.put_pawn('server',150,450,250); d.look_at('server',(0.0,-420.0,170.0))"; sleep 1
echo "W1 straight aft $(mark)"; py "f6.put_pawn('client',0,250,180); d.look_at('client',(0.0,-430.0,170.0))"; sleep 2
py "lt.cable('server','client','W1'); lt.cable('client','client','W1')"; $B "client|EvaStatus"; sleep 1; capl t6_w1_aft
for spot in "W2 -280 -900 300" "W3 260 -700 60" "W4 0 -1000 470"; do
  set -- $spot
  echo "$1 $(mark)"; py "f6.put_pawn('client',$2,$3,$4); d.look_at('client',(0.0,-420.0,170.0))"; sleep 2.5
  py "lt.cable('server','client','$1'); lt.cable('client','client','$1')"; $B "client|EvaStatus"; sleep 1; capl t6_${1,,}
done
py "d.set_view('client',-60,90)"; sleep 1.5; capl t6_a1_lookdown
since $M "CABLE\|tether [0-9]\|put at" | grep -v Bridge | cut -c40-900
echo "CORR $(corr $M)"

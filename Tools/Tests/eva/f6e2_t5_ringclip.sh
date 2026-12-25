#!/bin/bash
# F6e-2 (e9fe495): catch the life ring unclipped, then clip on at a D-ring: the ring should let go ("clipped on") and
# the strip show the clipped jets. Run after f6e_go.sh (client suited, outside, clipped; fresh mission = ring on its
# hook). The client is put back behind the door right before the throw (an unclipped floater drifts off the ship), and
# goes to the D-ring at once after the catch (the 60 s beacon ends in a tug pickup). TAG = lag level. Shots
# f6e2_<TAG>_rc_{ring,clipped}.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e2_lib.sh
loadf6e2; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout'); import importlib, s11; importlib.reload(s11)"; sleep 0.3
T=${TAG:-l0}; M=$(mark)
$B "client|EvaJets 100"; sleep 0.3; $B "client|EvaHold off"; sleep 0.3
py "d.teleport('server',150,-720,90)"; sleep 1.2; py "import s11; s11.aim_ring('server')"; sleep 0.4; py "d.key('server','LeftMouseButton',0.15)"; sleep 1.2
py "d.teleport('server',0,-470,90)"; sleep 1.0
$B "client|EvaUnclip"; sleep 1
py "import usetrace as u; u.put_still('client', 0, ${RY:--300}, 180); d.set_view('client', 0, -90)"; sleep 0.4
py "c=d.server_pawn('client').get_actor_location(); d.look_at('server',(c.x,c.y,c.z+20))"; sleep 0.3
echo "THROW $(mark)"; py "d.key('server','RightMouseButton',${THROW:-0.6})"
for i in 1 2 3 4 5 6; do sleep 0.5; grep -aq "catches the life ring" <(sed -n "$M,\$p" $LOG) && break; done
sleep 0.5; cape f6e2_${T}_rc_ring
echo "on the ring: $(st client | grep -a Client | grep -o 'clipped [a-z]*.*jets [^|]*' | head -1)"
echo "CLIP $(mark)"
py "import usetrace as u; u.put_still('client',-88,-330,120); d.look_at('client',(-88,-430,170),keep=True)"; sleep 0.5
py "f6e2.use_trace('client','rc'); p.use_pt('client',(-88,-430,170),1.6)"; sleep 3
cape f6e2_${T}_rc_clipped
echo "after: $(st client | grep -a Client | grep -o 'clipped [a-z]*.*jets [^|]*' | head -1)"
sed -n "$M,\$p" $LOG | grep -a "Ring\]\|Use begin\|Use complete\|Use stop\|clipped on to\|USE TRACE\|Tug" | grep -av "Bridge" | cut -c12-24,30-200 | head -16
echo "DONE $(mark)"

#!/bin/bash
# F6e-2: the wrist strip shows PUFFS while the jets are on standby on the life ring. The client floats clipped about 2 m
# behind the rear door (STATION HOLD on, jets live: "JETS NN% | HOLD"); the host takes the life ring off its hook, throws
# it from the doorway at the client; once the client holds the ring the strip should read "JETS NN% | PUFFS n/6". Run after
# f6e_go.sh. TAG = lag level. Shots f6e2_<TAG>_ring_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e2_lib.sh
loadf6e2; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout'); import importlib, s11; importlib.reload(s11)"; sleep 0.3
T=${TAG:-l0}; M=$(mark)
$B "client|EvaJets 100"; sleep 0.3; $B "client|EvaHold off"; sleep 0.3; py "import usetrace as u; u.put_still('client', 0, ${RY:--230}, 180)"; sleep 0.5; $B "client|EvaHold on"; sleep 2
[ -n "$UNCLIP" ] && { $B "client|EvaUnclip"; sleep 1; py "import usetrace as u; u.put_still('client', 0, ${RY:--230}, 180)"; sleep 0.5; }
py "d.set_view('client', 0, -90)"; sleep 0.5; cape f6e2_${T}_ring_before; echo "before: $(st client | grep -a Client | grep -o 'clipped [a-z]*.*jets [^|]*| hold [^|]*' | head -1 | cut -c1-160)"
py "d.teleport('server',150,-720,90)"; sleep 1.2; py "import s11; s11.aim_ring('server')"; sleep 0.4; py "d.key('server','LeftMouseButton',0.15)"; sleep 1.2
py "d.teleport('server',0,-470,90)"; sleep 1.2
py "c=d.server_pawn('client').get_actor_location(); d.look_at('server',(c.x,c.y,c.z+20))"; sleep 0.4
echo "THROW $(mark)"; py "d.key('server','RightMouseButton',${THROW:-0.6})"
for i in 1 2 3 4 5 6; do sleep 0.7; py "import s11; s11.ringpos('$T $i')"; done
cape f6e2_${T}_ring_on; echo "on the ring?: $(st client | grep -a Client | grep -o 'clipped [a-z]*.*move [a-z]*' | head -1 | cut -c1-200)"
sed -n "$M,\$p" $LOG | grep -a "LifeRing\|life ring\|Ring\]\|ring" | grep -av "Bridge\|RING l\|ringpos" | cut -c12-24,40-200 | head -12
grep -a "\[S11\] RING $T" $LOG | tail -6 | cut -c50-200
echo "DONE $(mark)"

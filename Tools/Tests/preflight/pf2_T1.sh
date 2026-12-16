#!/bin/bash
# Stage 3d T1: launch-shake retune. pf2_T1.sh TAG [lag_ms loss_pct]. Loose C-01..C-03 + cart, door shut, ShipShake x1 tracked 17 s.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh
P="import pf_driver as p, cargo_driver as d"; TAG=$1
$S/preflight/pf_setup.sh
$B "@py|$P; p.go('server','PF_DoorButton_Inside')"; sleep 0.8
$B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 2.2
$B "@py|$P; d.stop('server'); d.teleport('server',0,-800,-90); d.teleport('client',0,-1100,90)"; sleep 1.5
[ -n "$2" ] && $S/net_lag.sh $2 $3
$B "@py|$P; d.set_view('server',-20,90); d.set_view('client',-20,90)"; sleep 0.3
$B "@py|$P; p.track(17,0.5,tag='$TAG')" "server|ShipShake"; sleep 6
$S/cap_pie.sh pf2_T1_shake_${TAG} >/dev/null; sleep 12
$B "@py|$P; p.compare(tag='$TAG end')"; sleep 0.5
[ -n "$2" ] && $S/net_lag.sh 0 0

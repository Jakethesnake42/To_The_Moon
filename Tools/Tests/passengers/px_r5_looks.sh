#!/bin/bash
# Retest 5: six passengers (run px_six.py first), all seated, belts mixed (1A, 2B, 3A belted); looks + belt meshes on
# both screens, screenshot, then the client rejoins (late join) and both are checked again; then flip 1B and 1A.
cd $(dirname $0); source px_lib.sh
T=${1:-looks}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04 P-05 P-06; do $B "server|PaxSeat $id"; sleep 0.4; done
for id in P-01 P-04 P-05; do $B "server|PaxBelt $id"; sleep 0.4; done
py "d.teleport('server',0,-1500,90); d.set_view('server',-12,90); d.teleport('client',0,-1500,90); d.set_view('client',-12,90)"; sleep 0.5
py "d.teleport('client',-20,-800,-90); d.set_view('client',-22,-90)"; sleep 2
py "px.looks('seated $T')"; sleep 0.5
./px_cap.sh r5_six_looks >/dev/null 2>&1
$B "client|reconnect"; sleep 6
py "px.looks('late join $T')"; sleep 0.5
$B "server|PaxBelt P-02"; sleep 0.4; $B "server|PaxUnbelt P-01"; sleep 1.5
py "px.looks('flipped $T')"; sleep 0.5
$B "client|reconnect"; sleep 6
py "px.looks('late join 2 $T')"; sleep 0.5
since $M "LOOKS\| body \| belts \|sign lamp\|New passenger manifest" | cut -c1-240

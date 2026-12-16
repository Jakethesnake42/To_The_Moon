#!/bin/bash
# Stage 12 retest A (Boarding): faces right after boarding on both machines, icon sizes, pour/serve by host and client
# with au.Debug.ListWaves on each machine the frame its cup count changes, serve cancelled by a drop, FindTeleportSpot.
# Usage: s12r_a.sh [tag]
cd $(dirname $0); source s12_lib.sh
T=${1:-a}
P="$P, s12r"
M=$(mark); echo "MARK $M"
loads12; $B "@py|import importlib, s12r; importlib.reload(s12r)"; sleep 0.5
$B "server|MissionStart Passenger"; sleep 2
py "s12.mood('$T at gate')"; sleep 0.3
$B "server|PaxAboard All"; sleep 0.6
py "s12.mood('$T 0.6s after PaxAboard')"; sleep 1.4
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
sleep 1
py "s12.mood('$T seated'); s12r.sizes('$T')"; sleep 0.5
echo "--- host pours, serves P-03"
py "s12r.audiowatch(60,'$T')"; sleep 0.3
py "d.teleport('server',80,-800,0); d.teleport('client',80,-700,0)"; sleep 1.2
py "p.use('server','PX_GibbyFizz')"; sleep 1.5
py "px.face('server','P-03',100)"; sleep 1.2
py "s12.use_pax('server','P-03',0.8)"; sleep 2.0
echo "--- client pours, serves P-04"
py "d.teleport('server',-60,-1300,90); d.teleport('client',80,-800,0)"; sleep 1.2
py "p.use('client','PX_GibbyFizz')"; sleep 1.5
py "px.face('client','P-04',100)"; sleep 1.2
py "s12.use_pax('client','P-04',0.8)"; sleep 2.0
echo "--- client pours, serve cancelled by a drop"
py "d.teleport('client',80,-800,0)"; sleep 1.2
py "p.use('client','PX_GibbyFizz')"; sleep 1.5
py "px.face('client','P-02',100)"; sleep 1.2
py "s12.use_pax('client','P-02',0.8)"; sleep 0.5; py "d.key('client','LeftMouseButton')"; sleep 1.5
py "s12.cups('$T after drop'); s12.mood('$T end')"; sleep 0.5
$B "server|PaxStatus"; sleep 1
tail -n +$M $LOG | grep -a "LogPassengers\|S12\|Use begin\|Use complete\|Use.*cancel\|Use.*refus\|released\|handed\|^ \|Total:\|SFX_\|FindTeleportSpot\|Error\|Warning" | grep -v "Bridge\]\|LogAudio: Display: *$" | cut -c1-240

#!/bin/bash
# Stage 17 V2 carry test (2P PIE, a mission in Flight, Lvl_PassengerRun or Lvl_CargoRun). TAG names the shots/CSV.
# The client is revived, stood in the vented hold, blacked out; the host lifts it (RMB tap within reach), walks 2.5 s with
# a jump, taps to set down, lifts again and tosses (RMB held 0.6 s). Samples B_carry_<TAG>.csv; shots v2_carry_<TAG>_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v2_lib.sh
C=${C:?client name}; H=${H:?host name}; T=${TAG:-l0}
M=$(mark); echo "MARK $M"
$B "server|Revive $C" "server|Revive $H"; sleep 3; $B "server|EvaCycle open force"
py "d.teleport('client',0,-1000,90); d.teleport('server',-20,-1090,70)"; sleep 2
$B "server|VitalsSet Air 100 $H" "server|VitalsSet Warmth 100 $H"; sleep 0.3  # an unsuited host in the vented hold dies in about 75 s
v2py "v2.sample('B_carry_$T', 22)"; sleep 0.2
$B "server|Blackout $C"; sleep ${SETTLE:-1.8}
v2py "v2.look_body('server'); v2.gap('lift')"; sleep 0.2; rend Server
py "d.key('server','RightMouseButton',${LIFT:-0.3})"; sleep 1.2  # a 0.12 s press never registered in PIE
cap2 v2_carry_${T}_carried >/dev/null
local_v() { local mm=$(mark); $B "server|Vitals $C"; sleep 0.5; tail -n +$mm $LOG | grep -a "Vitals: $C" | grep -av Bridge | grep -ao "| [A-Za-z]*Out.*\|Dead.*" | cut -c1-80 | head -1; }
echo "carried: $(local_v)"
py "d.key('server','W',2.5)"; sleep 0.5; v2py "v2.pos('walking')"; sleep 0.5; py "d.key('server','SpaceBar',0.2)"; sleep 2.0
echo "after walk: $(local_v)"
py "d.key('server','RightMouseButton',${TAP:-0.18})"; sleep 1.2; v2py "v2.gap('set down')"; cap2 v2_carry_${T}_setdown >/dev/null
echo "set down: $(local_v)"
v2py "v2.look_body('server')"; sleep 0.2; rend Server; py "d.key('server','RightMouseButton',${LIFT:-0.3})"; sleep 1.0
v2py "v2.gap('relift')"; py "d.key('server','RightMouseButton',0.6)"; sleep 1.8; v2py "v2.gap('tossed')"
echo "tossed: $(local_v)"
sleep 0.5; grep -a "\[V2\] GAP" $LOG | tail -4 | sed 's/.*\[V2\] //'
vl $M | grep -av "Air set\|Warmth set" | head -30

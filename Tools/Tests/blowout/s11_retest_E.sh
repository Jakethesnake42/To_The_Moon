#!/bin/bash
# Stage 11 retest E: the eject fan. A fresh passenger run in AUTO Cruise; the seat belt sign off, P-01 and P-02 unbelted
# and standing side by side in the hold (X -45 / +45, Y -650, placed 0.6 s before the burst: the warning sends them
# back to their seats); the host on a handle, the client in the cockpit;
# EventBlowout; RingTimer 120; their positions in both worlds logged every 4 s for 40 s (FAN lines: lateral gap when
# 10-12 m out). Shots from the doorway at the end (s11_RE_<TAG>_fan).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
TAG=${TAG:-0}
[ "${SKIPGO:-0}" = "1" ] || bcruise
[ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $LAG ${LOSS:-2}
M=$(mark); echo "MARK $M"
$B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-01" "server|PaxUnbelt P-02"; sleep 0.4; $B "server|PaxStand P-01" "server|PaxStand P-02"; sleep 2.5
py "d.teleport('client',-58,-2470,-90); s11.at('server','BO_Handle_Rib1400_P',55)"; sleep 1.2
py "s11.hold('server','BO_Handle_Rib1400_P',8)"; sleep 0.8
$B "server|EventBlowout"; sleep 2.4; py "px.place('P-01',${XA:--45},${YP:--650},125,90); px.place('P-02',${XB:-45},${YP:--650},125,90)"; sleep 5; $B "server|RingTimer 120"
FAN="a={w:px.pax(d.pc(w)) for w in ('server','client')}; s11.log('FAN ' + ' | '.join('%s P-01 %s P-02 %s lat %.0f' % (w, s11._f(a[w]['P-01'].get_actor_location()), s11._f(a[w]['P-02'].get_actor_location()), ((a[w]['P-01'].get_actor_location().x-a[w]['P-02'].get_actor_location().x)**2+(a[w]['P-01'].get_actor_location().z-a[w]['P-02'].get_actor_location().z)**2)**0.5) for w in ('server','client')))"
for i in $(seq 1 10); do py "$FAN"; sleep 4; done
py "d._lookers.clear(); d.teleport('server',0,-470,90); d.look_at('server',(0,800,150)); d.teleport('client',-60,-560,90); d.look_at('client',(0,800,150))"; sleep 1.5; cap11 s11_RE_${TAG}_fan
tail -n +$M $LOG | grep -a "\[S11\] FAN\|out of the rear door\|drifts outside" | grep -av Bridge | cut -c40-330
[ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0

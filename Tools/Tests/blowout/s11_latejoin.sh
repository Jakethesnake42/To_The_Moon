#!/bin/bash
# Stage 11 late join with someone outside: a fresh passenger run in AUTO Cruise; EventBlowout with the host on a handle
# and P-01 standing in the hold (blown out), then PaxEject P-02 (a second floater). The client reconnects
# (client|reconnect = a late join in 2P PIE) and, once back, looks out of the door: the floaters with bubble and ring,
# the open door and the steady draft must all show on the joiner. Checks the client world's view of P-01/P-02 (position
# vs the server, the attached float meshes) and the client's OutsideStatus. Shots s11_J_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
[ "${SKIPGO:-0}" = "1" ] || bcruise
M=$(mark); echo "MARK $M"
$B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-01"; sleep 0.3; $B "server|PaxStand P-01"; sleep 2.5
py "px.place('P-01',60,-800,125,90); d.teleport('client',0,-1720,90); s11.at('server','BO_Handle_Rib200_S',55)"; sleep 1.2
py "s11.hold('server','BO_Handle_Rib200_S',8)"; sleep 0.8; $B "server|EventBlowout"; sleep 8
$B "server|PaxEject P-02"; sleep 1; $B "server|RingTimer 90"; sleep 0.5
MJ=$(mark); $B "client|reconnect"; waitlog $MJ "Join succeeded\|joined\|PostLogin" 40 | tail -2 | cut -c1-160; sleep 6
loads11 >/dev/null 2>&1
FL="[s11.log('JOIN %s %s %s %s' % (w, pid, s11._f(a.get_actor_location()), sorted(set(c.static_mesh.get_name() for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.static_mesh and c.is_visible() and ('Float' in c.static_mesh.get_name() or 'Bubble' in c.static_mesh.get_name()))))) for w in ('server','client') for pid, a in sorted(px.pax(d.pc(w)).items()) if pid in ('P-01','P-02')]"
py "$FL"; sleep 1
py "d.teleport('client',0,-470,90); d.look_at('client',(0,500,150))"; sleep 1.5; cap11 s11_J_joiner_view
M2=$(mark); $B "client|OutsideStatus"; sleep 1
tail -n +$MJ $LOG | grep -a "JOIN \|reconnect\|Join\|PostLogin" | grep -av "Bridge\]" | cut -c30-260 | head -12
tail -n +$M2 $LOG | grep -a "OutsideStatus" | cut -c50-240 | head -8

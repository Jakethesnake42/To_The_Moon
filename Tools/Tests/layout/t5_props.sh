#!/bin/bash
# F6a props, new layout (rear door at Y -400, outside is +Y): (1) C-02 thrown out of the open hatch at +Y 450 cm/s:
# expect "Lost overboard, billed". (2, B3) the client carries an extinguisher out of the hatch: kept while held,
# lost and billed when let go outside. Manual Cruise, client suited and clipped.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt
M=$(mark); echo "MARK $M"
py "d.teleport('server',60,-1720,-90)"; sleep 1
$B "client|EvaOut"; sleep 1.5; $B "client|EvaIn"; sleep 1.5; py "d.teleport('client',-60,-600,90)"; sleep 1
$B "server|EvaStatus"; sleep 1
echo "THROW $(mark)"
py "c=f5.put('C-02',0,-470,150); c.get_component_by_class(unreal.PrimitiveComponent).set_physics_linear_velocity(unreal.Vector(0,450,0))"; sleep 1.0; capl t5_crate_out; sleep 3
py "c=d.crates(d.pc('server'))['C-02']; f6.log('C-02 at %s hidden %s' % (c.get_actor_location(), c.is_hidden()))"
echo "CARRY $(mark)"
$B "client|RepairGive Extinguisher"; sleep 1.2
py "d.set_view('client',0,90); d.walk('client',0,-250,timeout=7)"; sleep 5
TL="e=[t for t in f5.tools('server','Extinguisher') if not t.is_on_hook()]; e=e[-1] if e else None"
for k in 1 2; do py "$TL; f6.log('HELD %d client %s tool %s held %s lost %s' % ($k, d.server_pawn('client').get_actor_location(), e.get_actor_location() if e else '-', e.is_held() if e else '-', e.is_lost() if e else '-'))"; sleep 1.5; done
capl t5_tool_outside
echo "LETGO $(mark)"; py "f5.grab('client')"; sleep 2.5
py "$TL; f6.log('AFTER tool %s lost %s' % (e.get_actor_location() if e else '-', e.is_lost() if e else '-'))"; sleep 1
capl t5_tool_letgo
since $M "Lost out of\|lost overboard\|Fee recorded\|Lost overboard\|Loose body guard\|HELD\|AFTER\|C-02 at\|put \|\[Grab\]\|^THROW\|^CARRY\|^LETGO\|ERROR\|Airlock:" | grep -v "Bridge\]" | cut -c30-260
echo "CORR $(corr $M)"

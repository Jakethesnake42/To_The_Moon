#!/bin/bash
# F6a props at the open hatch: (1) crate C-02 put in the airlock room and thrown out of the hatch (server velocity -X):
# expect "Lost out of the airlock hatch ... lost overboard, billed". (2) the client carries an extinguisher out through
# the hatch into Float: kept while held, lost and billed when let go outside.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/eva_lib.sh
[ "${SKIPGO:-0}" = "1" ] || OUTSIDE=0 goout
M=$(mark); echo "MARK $M"
$B "client|EvaOut"; sleep 1.2; $B "client|EvaIn"; sleep 1.2; py "d.teleport('client',-300,-560,0)"; sleep 1
es server server | grep -a "Airlock\|hatch" | head -2
echo "THROW $(mark)"
py "c=f5.put('C-02',-400,-510,150); c.get_component_by_class(unreal.PrimitiveComponent).set_physics_linear_velocity(unreal.Vector(-450,0,0))"; sleep 1.0; cap6 props_crate_out; sleep 3
py "c=d.crates(d.pc('server'))['C-02']; f6.log('C-02 at %s hidden %s' % (c.get_actor_location(), c.is_hidden()))"
echo "CARRY $(mark)"
$B "client|RepairGive Extinguisher"; sleep 1.2
py "d.set_view('client',0,180); d.walk('client',-640,-510,timeout=6)"; sleep 4
TL="e=[t for t in f5.tools('server','Extinguisher') if not t.is_on_hook()]; e=e[-1] if e else None"
for k in 1 2; do py "$TL; f6.log('HELD %d client %s tool %s held %s lost %s' % ($k, d.server_pawn('client').get_actor_location(), e.get_actor_location() if e else '-', e.is_held() if e else '-', e.is_lost() if e else '-'))"; sleep 1.5; done
cap6 props_tool_outside
echo "LETGO $(mark)"; py "f5.grab('client')"; sleep 2.5
py "$TL; f6.log('AFTER tool %s lost %s' % (e.get_actor_location() if e else '-', e.is_lost() if e else '-'))"; sleep 1
since $M "Lost out of\|lost overboard\|Fee recorded\|Lost overboard\|HELD\|AFTER\|C-02 at\|put \|\[Grab\]\|^THROW\|^CARRY\|^LETGO\|ERROR" | grep -v "Bridge\]" | cut -c30-230

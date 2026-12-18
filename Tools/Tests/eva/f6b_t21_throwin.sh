#!/bin/bash
# F6b round 5 test 21: Throw (RMB) inside still throws on the press. MissionStart Cargo; the client stands 1.5 m from
# crate CRATE (default C-01, the small one), grabs it, then holds RMB for 1.0 s: the "[Grab] ... threw" line must come
# within a frame or two of the press (Input.+key), not at the release. Run twice for the host with WHO=server.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b
W=${WHO:-client}; C=${CRATE:-C-01}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
py "c=d.crates(d.pc('server'))['$C']; v=c.get_actor_location(); import usetrace as u; f6b.log('CRATE $C at %s' % f6b._v(v)); d.teleport('$W', v.x - 150, v.y); d.look_at('$W','$C',keep=True)"; sleep 1.5
py "d.key('$W','LeftMouseButton',0.2)"; sleep 1.2
py "d._lookers.clear()"; sleep 0.2
echo "PRESS $(mark)"; py "d.key('$W','RightMouseButton',1.0)"; sleep 1.8
since $M "CRATE \|Input.+key RightMouse\|Input.-key RightMouse\|key up RightMouse\|\[Grab\] .*\(grabbed\|threw\|dropped\)" | grep -v "Bridge\] py ok" | cut -c1-230

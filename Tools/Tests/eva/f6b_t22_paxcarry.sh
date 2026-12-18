#!/bin/bash
# F6b round 5 test 22 (Lvl_PassengerRun): passenger pick-up and put-down still work on RMB after the F6b charged-throw
# change (the Throw key: Completed now ends a charge, outside only). The client picks P-01 out of its seat, steps back
# and puts it down where it stands. Pass: "picks" and "put down" lines, P-01 on the floor, not attached.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers; source px_lib.sh
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard P-01"; sleep 2; $B "server|PaxSeat P-01"; sleep 0.8
py "px.face('client','P-01',110,(1,0))"; sleep 1.2
py "px.aim('client','P-01',25)"; sleep 0.5
echo "PICK $(mark)"; py "d.key('client','RightMouseButton')"; sleep 1.5
py "a=px.pax(d.pc('server'))['P-01']; px.log('CARRY attached to %s' % a.get_attach_parent_actor())"
py "d._lookers.pop('client',None); d.walk('client',${PUTX:-0},${PUTY:--1750},look=None,timeout=3)"; sleep 3.2
py "d.set_view('client',-15,${PUTYAW:-90})"; sleep 0.6
# Walk to the aisle (PUTX, PUTY) and face down it (PUTYAW): a floor put-down; facing a seat puts them in it
echo "PUT $(mark)"; py "d.key('client','RightMouseButton')"; sleep 1.5
py "a=px.pax(d.pc('server'))['P-01']; px.log('AFTER P-01 at %s attached %s' % (px._f(a.get_actor_location()), a.get_attach_parent_actor()))"; sleep 0.5
since $M "CARRY\|AFTER\|picks\|carry mode\|no clear\|boxed\|last resort\|put down\|puts\|\[Grab\]" | grep -v "Bridge\]" | cut -c1-240

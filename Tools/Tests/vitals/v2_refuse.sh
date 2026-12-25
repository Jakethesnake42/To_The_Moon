#!/bin/bash
# Stage 17 V2 carry refusals (2P/3P PIE, mission in Flight, Lvl_PassengerRun): the host lifts the blacked-out client and
# walks out of the open rear door (DoorPlane set-down, "Grab their hand outside."), lifts again, then (teleported with the
# body) takes a passenger's hand ("Your hands are full."), the pilot seat and the jump seat (refused). Shots v2_ref_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v2_lib.sh
source $SH2/names.sh
M=$(mark); echo "MARK $M"
$B "server|Revive $C"; sleep 3; $B "server|EvaCycle open force"
py "d.teleport('client',0,-900,90); d.teleport('server',-20,-990,70)"; sleep 2
$B "server|Blackout $C"; sleep 2.2; lift
if [ "${SKIPDOOR:-0}" != 1 ]; then
py "d.set_view('server',-5,90)"; sleep 0.2; py "d.key('server','W',${DOORWALK:-2.6})"; sleep 2.4; cap2 v2_ref_door >/dev/null; sleep 1
v2py "v2.pos('door')"; sleep 0.3; grep -a "\[V2\] POS door" $LOG | tail -1 | sed 's/.*POS/POS/'
tail -n +$M $LOG | grep -a "DoorPlane\|off .*shoulder\|Grab their hand" | grep -av Bridge | cut -c12-24,40-220
echo "-- relift"; py "d.teleport('server',0,-600,90)"; sleep 1; lift
fi
echo "-- passenger"; py "import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers'); import px; ps=px.pax(d.pc('server')); [unreal.log('[V2] PAX %s %s' % (k, v.get_actor_location())) for k,v in ps.items()]"; sleep 0.4
grep -a "\[V2\] PAX" $LOG | grep -v "py ok" | tail -4 | sed 's/.*\[V2\] //; s/<Struct[^{]*//'
P1=$(grep -a "\[V2\] PAX P-01" $LOG | tail -1 | grep -o "x: [-0-9.]*, y: [-0-9.]*" | sed 's/x: //; s/, y: / /')
read PX PY <<< "$P1"; echo "P-01 at $PX $PY"
py "d.teleport('server', $PX + 0, $PY + 110, -90)"; sleep 1; py "d.look_at('server', ($PX, $PY, 110))"; sleep 0.2; rend Server
m=$(mark); tapkey server E 0.2 "hands are full\|Unbuckle\|hand"; tail -n +$m $LOG | grep -a "hands are full\|Unbuckle\|(to " | grep -av Bridge | cut -c40-200 | head -2; cap2 v2_ref_passenger >/dev/null
echo "-- pilot seat"; py "d.teleport('server', -58, -2620, -90)"; sleep 0.8; m=$(mark); py "p.use('server','FD_PilotSeat')"; sleep 2.5
tail -n +$m $LOG | grep -a "crewmate\|refus\|Pilot\|sits\|seat" | grep -av Bridge | cut -c40-220 | head -4; cap2 v2_ref_pilot >/dev/null
echo "-- jump seat"; py "d.teleport('server', -120, -2330, -90)"; sleep 0.8; py "d.look_at('server', (-120,-2440,100))"; sleep 0.2; rend Server; m=$(mark); py "d.key('server','E',0.2)"; sleep 1.5
tail -n +$m $LOG | grep -a "crewmate\|refus\|JumpSeat\|sits\|seat" | grep -av Bridge | cut -c40-220 | head -4; cap2 v2_ref_jumpseat >/dev/null
tail -n +$M $LOG | grep -a "lifts\|off .*shoulder\|clock" | grep -av Bridge | cut -c12-24,40-200 | tail -6
$B "server|EvaCycle close force"

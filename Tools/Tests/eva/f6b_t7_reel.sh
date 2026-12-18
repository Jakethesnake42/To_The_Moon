#!/bin/bash
# F6b test 7 (one AUTO Cruise, runs into Docking): reel-in with a clipped tool. Both players go out; the client takes the
# rivet gun out there (clipped to the belt) and lets go of it, so it hangs on its cord. Docking reels everyone in: the gun
# should come in on the belt ("comes along on the belt" / "brought in on the belt"), with no Loose body guard rescues.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "import usetrace as u; u.put_still('client',-520,-1300,300); u.put_still('server',-420,-1000,560)"; sleep 0.6
$B "client|RepairGive RivetGun"; sleep 1.2; py "d.key('client','LeftMouseButton',0.15)"; sleep 1.0
py "f6b.log('REEL gun out ' + f6b.tool_line('RivetGun'))"
echo "WAIT $(mark)"; waitlog $M "ArrivalReelIn started|reeling in" 70
sleep 9; py "f6b.log('REEL gun after ' + f6b.tool_line('RivetGun'))"; capl f6b_reel_gun_aboard
since $M "Lanyard\|REEL\|Loose body guard\|Hauled in\|reeling in\|ArrivalReelIn\|trailed" | grep -v "Bridge\]" | cut -c30-260

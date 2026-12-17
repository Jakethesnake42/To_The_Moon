#!/bin/bash
# F6b test 5 (one AUTO Cruise): the antenna dish and the lanyards. A: Antenna Broken: the dish is torn off and drifts to the
# end of its 3 m cable (seat distance and the server/client gap tracked). B: the client floats 1 m from the dish and
# presses Grab (LMB) at it. C: the client takes the mallet, lets go of it (Grab, no rail in reach): it should dangle about
# 60 cm on its lanyard and bonk; then Grab at it again. D: a hull plate let go outside drifts about 3 s, then lost (100).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "import usetrace as u; u.put_still('server',-420,-1000,560); d.look_at('server',(0,-850,520),keep=True)"
echo "A_TEAR $(mark)"; $B "server|ShipDamage Antenna Broken"; py "f6b.track(f6b.dish_line, 8.0, 0.5, 'DISH')"; sleep 3.5; capl f6b_dish_dangling; sleep 5
echo "B_GRAB $(mark)"; py "f6b.float_near('client', f6b.dish().get_actor_location(), 110, 30)"; sleep 0.8; py "f6b.float_near('client', f6b.dish().get_actor_location(), 110, 30)"; sleep 0.3
py "d.key('client','LeftMouseButton',1.5)"; sleep 2.0; capl f6b_dish_grab; $B "server|EvaStatus"; sleep 0.5
py "d.key('client','LeftMouseButton',0.1)"; sleep 0.6
echo "C_LANYARD $(mark)"; py "import usetrace as u; u.put_still('client',-520,-1300,300)"; sleep 0.6; $B "client|RepairGive Mallet"; sleep 1.2
py "d.key('client','LeftMouseButton',0.15)"; py "f6b.track(lambda: f6b.tool_line('Mallet'), 6.0, 0.5, 'LANYARD')"; sleep 3.0; capl f6b_lanyard_dangle; sleep 3.2
py "t=f6b.tools('Mallet','server')[0].get_actor_location(); d.look_at('client',(t.x,t.y,t.z),keep=True)"; sleep 0.3; py "d.key('client','LeftMouseButton',1.0)"; sleep 1.5
py "f6b.log('LANYARD after grab ' + f6b.tool_line('Mallet'))"
echo "D_LOST $(mark)"; py "d.key('client','LeftMouseButton',0.1)"; sleep 0.5; $B "client|RepairGive HullPlate"; sleep 1.2
py "d.key('client','LeftMouseButton',0.15)"; py "f6b.go_plate('CabinPort', 5.0, 0.5, 'LOST')"; sleep 5.5
$B "server|EvaStatus"; sleep 0.6
jlog $M | grep -v "tether is not optional\|Draft"; since $M "TRK\|LANYARD\|Grab\]\|caught\|let go\|5F5A9D7D49B: suit\|Job Antenna" | grep -v "Bridge\]" | cut -c30-300
